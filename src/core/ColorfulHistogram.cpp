#include "core/ColorfulHistogram.h"

#include <cmath>

#include "core/Foundation.h"

#include "core/ColorRange.h"
#include "core/Gradient.h"
#include "core/numeric/DoubleScaleCreator.h"
#include "core/numeric/NumericConverter.h"

#include <QFontMetricsF>
#include <QPainter>

namespace fr {

namespace {
QSizeF measure(const QFontMetricsF& fm, const QString& s) { return QSizeF(fm.horizontalAdvance(s), fm.height()); }
void drawString(QPainter& g, const QString& s, const QPointF& p) { g.drawText(QRectF(p, QSizeF(100000, 10000)), Qt::AlignLeft | Qt::AlignTop, s); }
// $"{v:P0}" (.NET Framework percent pattern "n %")
QString percent(double v, int decimals) { return numeric::formatN(v * 100.0, decimals) + QStringLiteral(" %"); }
}  // namespace

ColorfulHistogram::ColorfulHistogram()
    : colorRange_(std::make_shared<ColorRange>(std::make_shared<Gradient>(QColor(255, 0, 0), QColor(0, 0, 255)), 0.0, 10.0)),
      barBorderPen_(QPen(colorFromArgb(128, 0, 0, 0), 0.5)),
      borderPen_(QColor(Qt::black), 1.0),
      gridPen_(colorFromArgb(128, 128, 128, 128), 1.0),
      font_(QStringLiteral("Microsoft Sans Serif") /* GDI+ maps "MS Sans Serif" to this TrueType font */) {
    font_.setPointSizeF(8.25);
}

void ColorfulHistogram::draw(QPainter& g, const QRectF& drawingRectangle) {
    if (noOfBins() <= 0) return;
    const std::vector<int> bins = createBins();
    double maxCount = 0.0;
    g.save();
    g.setRenderHint(QPainter::Antialiasing, true);
    g.setRenderHint(QPainter::TextAntialiasing, true);
    for (int i = 0; i < noOfBins(); i++) maxCount = std::max(maxCount, static_cast<double>(bins[static_cast<size_t>(i)]));
    if (maxCount == 0.0) {
        g.restore();
        return;
    }
    const double n = static_cast<double>(histogramData_.size());
    double maxValue = std::min(1.0, 1.1 * maxCount / n);
    const numeric::DoubleScaleCreator yScale(0.0, maxValue, 5, true);
    maxValue = yScale.scaleEndValue();
    int decimals = 0;
    if (adaptiveYAxisDecimals_ && yScale.noOfMarkers() > 1) {
        const double step = std::abs(yScale.markerValue(1) - yScale.markerValue(0)) * 100.0;
        while (decimals < 2 && step * std::pow(10.0, decimals) < 0.999) decimals++;
        if (decimals < 2 && std::abs(step * std::pow(10.0, decimals) - std::round(step * std::pow(10.0, decimals))) > 1e-6) decimals++;
    }
    g.setFont(font_);
    const QFontMetricsF fm(font_, g.device());
    QSizeF xLabelSize(0, 0);
    for (int j = 0; j < xAxisScaleCreator_->noOfMarkers(); j++) {
        const QSizeF s = measure(fm, xAxisNumericConverter_->toString(xAxisScaleCreator_->markerValue(j)));
        xLabelSize = QSizeF(std::max(xLabelSize.width(), s.width()), std::max(xLabelSize.height(), s.height()));
    }
    QSizeF yLabelSize(0, 0);
    for (int k = 0; k < yScale.noOfMarkers(); k++) {
        const QSizeF s = measure(fm, percent(yScale.markerValue(k), decimals));
        yLabelSize = QSizeF(std::max(yLabelSize.width(), s.width()), std::max(yLabelSize.height(), s.height()));
    }
    const QSizeF sizeF3 = measure(fm, xAxisCaption_);
    const QSizeF sizeF4 = measure(fm, yAxisCaption_);
    const float num5 = std::max(static_cast<float>(sizeF4.height() + yLabelSize.width()), static_cast<float>(xLabelSize.width() / 2.0));
    const QRectF rect(static_cast<int>(drawingRectangle.left() + num5), static_cast<int>(drawingRectangle.top() + yLabelSize.height() / 2.0),
                      std::max(1, static_cast<int>(drawingRectangle.width() - num5 - xLabelSize.width() / 2.0 - 1.0)),
                      std::max(1, static_cast<int>(drawingRectangle.height() - yLabelSize.height() / 2.0 - xLabelSize.height() - sizeF3.height() - 1.0)));
    const float barWidth = static_cast<float>(rect.width() / ((endValue_ - startValue_) / binWidth_));
    // Graphics.Clear
    g.save();
    g.setCompositionMode(QPainter::CompositionMode_Source);
    g.setClipping(false);
    g.resetTransform();
    g.fillRect(QRect(0, 0, g.device()->width(), g.device()->height()), backColor_);
    g.restore();
    g.fillRect(rect, histogramBackColor_);
    for (int l = 0; l < xAxisScaleCreator_->noOfMarkers(); l++) {
        const double v = xAxisScaleCreator_->markerValue(l);
        const int x = static_cast<int>(rect.left()) + static_cast<int>(static_cast<float>(v - startValue_) / static_cast<float>(endValue_ - startValue_) *
                                                                       static_cast<float>(rect.width()));
        const QString text = xAxisNumericConverter_->toString(v);
        const QSizeF s = measure(fm, text);
        g.setPen(fontColor_);
        drawString(g, text, QPointF(x - s.width() / 2.0, rect.bottom()));
        g.setPen(gridPen_);
        g.drawLine(QPoint(x, static_cast<int>(rect.top())), QPoint(x, static_cast<int>(rect.bottom())));
    }
    for (int m = 0; m < yScale.noOfMarkers(); m++) {
        const double v = yScale.markerValue(m);
        const int y = static_cast<int>(rect.bottom()) - static_cast<int>(static_cast<float>(v / maxValue) * static_cast<float>(rect.height()));
        const QString text = percent(v, decimals);
        const QSizeF s = measure(fm, text);
        g.setPen(fontColor_);
        drawString(g, text, QPointF(rect.left() - s.width(), y - yLabelSize.height() / 2.0));
        g.setPen(gridPen_);
        g.drawLine(QPoint(static_cast<int>(rect.left()), y), QPoint(static_cast<int>(rect.right()), y));
    }
    g.setPen(fontColor_);
    drawString(g, xAxisCaption_, QPointF(rect.left() + (rect.width() - sizeF3.width()) / 2.0, rect.bottom() + sizeF3.height()));
    const QPointF point(rect.left() - 3.0 * sizeF4.height(), rect.bottom() - (rect.height() - sizeF4.width()) / 2.0);
    g.save();
    g.translate(point);
    g.rotate(-90.0);
    g.translate(-point);
    drawString(g, yAxisCaption_, point);
    g.restore();

    g.setClipRect(rect);
    for (int i = 0; i < noOfBins(); i++) {
        const float h = static_cast<float>(bins[static_cast<size_t>(i)]) / static_cast<float>(n) / static_cast<float>(maxValue) * static_cast<float>(rect.height());
        const QRectF bar(rect.left() + i * barWidth, rect.top() + rect.height() - h, barWidth, h);
        g.fillRect(bar, colorRange_->getColor(startValue_ + (i + 0.5) * binWidth_));
        if (barBorderPen_) {
            g.setPen(*barBorderPen_);
            g.setBrush(Qt::NoBrush);
            g.drawRect(bar);
        }
    }
    g.setClipping(false);
    g.setPen(borderPen_);
    g.setBrush(Qt::NoBrush);
    g.drawRect(rect);
    g.restore();
}

std::vector<int> ColorfulHistogram::createBins() const {
    const int count = noOfBins();
    std::vector<int> bins(static_cast<size_t>(std::max(0, count)), 0);
    for (double v : histogramData_) {
        int bin = static_cast<int>((v - startValue_) / binWidth_);
        if (includeOutOfRangeValues_ || cumulative_) bin = std::max(std::min(bin, count - 1), 0);
        if (bin >= 0 && bin < count) bins[static_cast<size_t>(bin)]++;
    }
    if (cumulative_) {
        int sum = 0;
        for (int i = 0; i < count - 1; i++) sum = bins[static_cast<size_t>(i)] = sum + bins[static_cast<size_t>(i)];  // sic: last bin not accumulated
    }
    return bins;
}

}  // namespace fr
