#include "core/exporters/ImageExporter.h"

#include "core/ColorRange.h"
#include "core/Document.h"
#include "core/Gradient.h"
#include "core/JpegEncodingInfo.h"
#include "core/RouteLineSettings.h"
#include "core/Session.h"
#include "core/SessionCollection.h"
#include "core/SessionSettings.h"
#include "core/Strings.h"
#include "core/numeric/NumericConverter.h"
#include "core/numeric/ScaleCreatorBase.h"
#include "io/QuickRouteJpegExtensionData.h"

#include <QBuffer>
#include <QFont>
#include <QFontMetricsF>
#include <QLinearGradient>
#include <QPainter>

namespace fr::exporters {

namespace {
// GDI+ Font(family, size, GraphicsUnit.Pixel)
QFont pixelFont(const QString& family, double pixelSize) {
    QFont f(family);
    f.setPointSizeF(pixelSize * 72.0 / 96.0);  // QImage default resolution is 96 dpi
    return f;
}
}  // namespace

ImageExporter::ImageExporter(const DocumentPtr& document) : ImageExporter(document, document->sessions(), nullptr) {}
ImageExporter::ImageExporter(const DocumentPtr& document, const SessionCollectionPtr& sessions) : ImageExporter(document, sessions, nullptr) {}
ImageExporter::ImageExporter(const DocumentPtr& document, QIODevice* outputStream) : ImageExporter(document, document->sessions(), outputStream) {}
ImageExporter::ImageExporter(const DocumentPtr& document, const SessionCollectionPtr& sessions, QIODevice* outputStream)
    : document_(document), sessions_(sessions), outputStream_(outputStream), properties_(std::make_shared<ImageExporterProperties>()) {
    properties_->setSessionSettings(std::make_shared<SessionSettings>());
}

void ImageExporter::exportImage() {
    createImage();
    // SetExifData + SetQuickRouteExtensionData (the EXIF tags are written into the encoded JPEG).
    setQuickRouteExtensionData();
}

void ImageExporter::createImage() {
    const ImageExporterProperties& p = *properties_;
    const SessionSettingsPtr sessionSettings = p.sessionSettings() ? p.sessionSettings() : (*document_->sessions())[0]->settings();
    const RouteLineSettingsPtr routeLineSettings = sessionSettings->routeLineSettingsCollection().at(p.colorCodingAttribute());
    const QImage bitmap = document_->createMapAndRouteImage(p.showMap(), p.percentualSize(), *sessions_, p.colorCodingAttribute(),
                                                            p.secondaryColorCodingAttribute(), p.routeDrawingMode(), p.sessionSettings());
    const QColor penColor = colorFromArgb(255, 64, 64, 64);
    const QFont font = pixelFont("Calibri", 18.6f);
    const QColor brush = colorFromArgb(192, 255, 255, 255);
    const QFont font2 = pixelFont("Calibri", 13.3f);
    const QColor brush2 = colorFromArgb(128, 255, 255, 255);
    const QFont font3 = pixelFont("Calibri", 13.3f);
    const QColor brush3 = colorFromArgb(128, 255, 255, 255);
    const QFont font4 = pixelFont("Calibri", 13.3f);
    const QColor brush4 = colorFromArgb(192, 255, 255, 255);

    image_ = QImage(bitmap.width() + 2, bitmap.height() + exportImageHeaderHeight + 3, QImage::Format_ARGB32_Premultiplied);
    image_.fill(Qt::transparent);
    QPainter g(&image_);
    mapBounds_ = QRect(1, 66, bitmap.width(), bitmap.height());
    g.drawImage(1, 66, bitmap);
    g.setPen(QPen(penColor, 1.0));
    g.setBrush(Qt::NoBrush);
    g.drawRect(0, 0, image_.width() - 1, image_.height() - 1);
    g.drawLine(0, 65, image_.width(), 65);
    g.fillRect(QRect(1, 1, image_.width() - 2, 64), Qt::black);
    QLinearGradient lg(QPointF(0, 0), QPointF(0, 28));
    lg.setColorAt(0.0, colorFromArgb(255, 64, 64, 64));
    lg.setColorAt(1.0, colorFromArgb(255, 24, 24, 24));
    g.fillRect(QRect(1, 1, image_.width() - 2, 28), QBrush(lg));
    const QImage headerLogo(QStringLiteral(":/icons/HeaderLogo.png"));  // FastRoute: only available when the resources are linked
    if (!headerLogo.isNull()) g.drawImage(17, 7, headerLogo);
    g.setRenderHint(QPainter::TextAntialiasing, true);
    g.setRenderHint(QPainter::Antialiasing, true);
    auto drawString = [&](const QString& s, const QFont& f, const QColor& c, const QPointF& pt) {
        g.setFont(f);
        g.setPen(c);
        g.drawText(QRectF(pt, QSizeF(10000, 1000)), Qt::AlignLeft | Qt::AlignTop, s);
    };
    drawString(QStringLiteral("FastRoute"), font, brush, QPointF(75, 6));
    drawString(fr::format(Strings::Version(), Document::getVersionString()), font2, brush2, QPointF(77, 28));
    drawString(Strings::WebsiteShortUrl(), font3, brush3, QPointF(77, 42));
    if (p.routeDrawingMode() == Document::RouteDrawingMode::Extended && p.colorRangeProperties()) {
        drawColorRange(g, font4, *routeLineSettings, brush4);
    }
}

void ImageExporter::drawColorRange(QPainter& g, const QFont& colorRangeScaleFont, const RouteLineSettings& routeLineSettings,
                                   const QColor& colorRangeScaleBrush) {
    const ColorRangeProperties& crp = *properties_->colorRangeProperties();
    const numeric::ScaleCreatorBase& sc = *crp.scaleCreator();
    const numeric::NumericConverter& nc = *crp.numericConverter();
    const QSize size(std::max(100, std::min(300, image_.width() - 300)), 16);
    const QFontMetricsF fm(colorRangeScaleFont, &image_);
    const QSizeF sizeF(fm.horizontalAdvance(nc.toString(std::optional<double>(sc.lastMarkerValue()))), fm.height());
    const QSizeF sizeF2(fm.horizontalAdvance(" " + crp.scaleUnit()), fm.height());
    const QRect rect(QPoint(image_.width() - 1 - 16 - static_cast<int>(sizeF2.width()) - static_cast<int>(sizeF.width()) / 2 - size.width(), 20), size);
    Gradient::fillCheckerboardRectangle(g, rect, 8);
    routeLineSettings.colorRange()->gradient()->draw(g, rect, 0.0, 1.0, Gradient::Direction::Horizontal, routeLineSettings.alphaAdjustment());
    g.setFont(colorRangeScaleFont);
    // .NET rectangle: Bottom = Top + Height
    const int rectBottom = rect.y() + rect.height();
    const int rectRight = rect.x() + rect.width();
    int num = 0;
    const ColorRange& cr = *routeLineSettings.colorRange();
    for (double v = sc.firstMarkerValue(); v <= sc.lastMarkerValue(); v += sc.markerInterval()) {
        const int x = rect.left() + static_cast<int>((v - cr.startValue()) / (cr.endValue() - cr.startValue()) * rect.width());
        g.setPen(QPen(colorFromArgb(192, 0, 0, 0), 1.0));
        g.drawLine(x, rect.top(), x, rectBottom);
        if (v == sc.firstMarkerValue() || static_cast<float>(x - num) > sizeF.width()) {
            g.setPen(colorRangeScaleBrush);
            const QString s = nc.toString(std::optional<double>(v));
            g.drawText(QRectF(x - 5000, rectBottom + 2.0, 10000, 1000), Qt::AlignHCenter | Qt::AlignTop, s);
            num = x;
        }
    }
    g.setPen(QPen(QColor(128, 128, 128), 1.0));
    g.setBrush(Qt::NoBrush);
    g.drawRect(QRect(rect.left() - 1, rect.top() - 1, rect.width() + 2, rect.height() + 1));
    g.setPen(colorRangeScaleBrush);
    const double captionRight = rect.left() - sizeF.width() / 2.0;
    g.drawText(QRectF(captionRight - 10000, rectBottom + 2.0, 10000, 1000), Qt::AlignRight | Qt::AlignTop, crp.scaleCaption() + " ");
    g.drawText(QRectF(rectRight + sizeF.width() / 2.0, rectBottom + 2.0, 10000, 1000), Qt::AlignLeft | Qt::AlignTop, " " + crp.scaleUnit());
}

void ImageExporter::setQuickRouteExtensionData() {
    const IImageEncodingInfo& enc = *properties_->encodingInfo();
    if (!outputStream_) throw Exception(QStringLiteral("ImageExporter: no output stream"));
    if (enc.mimeType() == "image/jpeg") {
        QBuffer buffer;
        buffer.open(QIODevice::WriteOnly);
        if (!enc.save(image_.convertToFormat(QImage::Format_RGB32), &buffer)) throw Exception(QStringLiteral("Could not encode the JPEG image."));
        const double quality = static_cast<const JpegEncodingInfo&>(enc).quality();
        // SetExifData (GPS position, JPEG quality, Software)
        QByteArray jpeg = io::setQuickRouteExportExif(buffer.data(), *document_, quality);
        // QuickRouteJpegExtensionData.FromImageExporter(this).EmbedDataInImage(...)
        const QByteArray out = io::embedQuickRouteExtension(jpeg, *document_, sessions_, imageBounds(), mapBounds_, properties_->percentualSize());
        if (outputStream_->write(out) != out.size()) throw Exception(QStringLiteral("Could not write the image."));
        return;
    }
    if (!enc.save(image_, outputStream_)) throw Exception(QStringLiteral("Could not write the image."));
}

}  // namespace fr::exporters
