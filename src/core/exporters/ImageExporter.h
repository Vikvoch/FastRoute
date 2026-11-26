// Port of QuickRoute.BusinessEntities.Exporters.ImageExporter: the "export image" (map + route with a QuickRoute
// header). JPEG output gets the QuickRoute EXIF tags and the QuickRoute JPEG extension data (route data embedded
// in APP0 segments) exactly like the original.
#pragma once

#include "core/Fwd.h"
#include "core/exporters/ImageExporterProperties.h"

#include <QImage>
#include <QRect>

class QIODevice;
class QPainter;
class QFont;

namespace fr::exporters {

class ImageExporter;
using ImageExporterPtr = std::shared_ptr<ImageExporter>;

class ImageExporter {
public:
    explicit ImageExporter(const DocumentPtr& document);
    ImageExporter(const DocumentPtr& document, const SessionCollectionPtr& sessions);
    ImageExporter(const DocumentPtr& document, QIODevice* outputStream);
    ImageExporter(const DocumentPtr& document, const SessionCollectionPtr& sessions, QIODevice* outputStream);

    const DocumentPtr& document() const { return document_; }
    const SessionCollectionPtr& sessions() const { return sessions_; }
    QIODevice* outputStream() const { return outputStream_; }
    void setOutputStream(QIODevice* v) { outputStream_ = v; }
    const ImageExporterPropertiesPtr& properties() const { return properties_; }
    void setProperties(const ImageExporterPropertiesPtr& v) { properties_ = v; }

    // Rectangle.Empty (QRect()) before export.
    QRect imageBounds() const { return image_.isNull() ? QRect() : QRect(QPoint(0, 0), image_.size()); }
    const QRect& mapBounds() const { return mapBounds_; }
    const QImage& image() const { return image_; }

    // Renders the image and writes it to outputStream(). Throws fr::Exception on write errors.
    void exportImage();
    // C# name (Export) kept as an alias.
    void export_() { exportImage(); }

private:
    void createImage();
    void drawColorRange(QPainter& g, const QFont& colorRangeScaleFont, const RouteLineSettings& routeLineSettings, const QColor& colorRangeScaleBrush);
    void setQuickRouteExtensionData();

    static constexpr int exportImageHeaderHeight = 64;
    static constexpr int exportImageBorderWidth = 1;

    DocumentPtr document_;
    SessionCollectionPtr sessions_;
    QIODevice* outputStream_ = nullptr;
    ImageExporterPropertiesPtr properties_;
    QRect mapBounds_;
    QImage image_;
};

}  // namespace fr::exporters
