// Port of QuickRoute.BusinessEntities.ColorfulHistogram: a histogram whose bars are colored by a color range,
// drawn with a QPainter (used by the lap histogram panel).
#pragma once

#include "core/Fwd.h"

#include <QColor>
#include <QFont>
#include <QPen>
#include <QRectF>
#include <QString>

#include <cmath>
#include <optional>
#include <vector>

class QPainter;

namespace fr {

class ColorfulHistogram {
public:
    ColorfulHistogram();

    std::vector<double>& histogramData() { return histogramData_; }
    const std::vector<double>& histogramData() const { return histogramData_; }
    void setHistogramData(const std::vector<double>& v) { histogramData_ = v; }
    const ColorRangePtr& colorRange() const { return colorRange_; }
    void setColorRange(const ColorRangePtr& v) { colorRange_ = v; }
    double barSpacing() const { return barSpacing_; }
    void setBarSpacing(double v) { barSpacing_ = v; }
    // nullopt = C# null (no bar borders)
    const std::optional<QPen>& barBorderPen() const { return barBorderPen_; }
    void setBarBorderPen(const std::optional<QPen>& v) { barBorderPen_ = v; }
    double startValue() const { return startValue_; }
    void setStartValue(double v) { startValue_ = v; }
    double endValue() const { return endValue_; }
    void setEndValue(double v) { endValue_ = v; }
    double binWidth() const { return binWidth_; }
    void setBinWidth(double v) { binWidth_ = v; }
    const QPen& borderPen() const { return borderPen_; }
    void setBorderPen(const QPen& v) { borderPen_ = v; }
    const QPen& gridPen() const { return gridPen_; }
    void setGridPen(const QPen& v) { gridPen_ = v; }
    const QColor& fontColor() const { return fontColor_; }
    void setFontColor(const QColor& v) { fontColor_ = v; }
    const QColor& histogramBackColor() const { return histogramBackColor_; }
    void setHistogramBackColor(const QColor& v) { histogramBackColor_ = v; }
    const QString& xAxisCaption() const { return xAxisCaption_; }
    void setXAxisCaption(const QString& v) { xAxisCaption_ = v; }
    const QString& yAxisCaption() const { return yAxisCaption_; }
    void setYAxisCaption(const QString& v) { yAxisCaption_ = v; }
    bool includeOutOfRangeValues() const { return includeOutOfRangeValues_; }
    void setIncludeOutOfRangeValues(bool v) { includeOutOfRangeValues_ = v; }
    // FastRoute: when set, the y-axis percentages get just enough decimals (at most 2) to tell the labels apart.
    // Off by default: exported images keep the original whole percents.
    void setAdaptiveYAxisDecimals(bool v) { adaptiveYAxisDecimals_ = v; }
    const numeric::ScaleCreatorBasePtr& xAxisScaleCreator() const { return xAxisScaleCreator_; }
    void setXAxisScaleCreator(const numeric::ScaleCreatorBasePtr& v) { xAxisScaleCreator_ = v; }
    const numeric::NumericConverterPtr& xAxisNumericConverter() const { return xAxisNumericConverter_; }
    void setXAxisNumericConverter(const numeric::NumericConverterPtr& v) { xAxisNumericConverter_ = v; }
    const QFont& font() const { return font_; }
    void setFont(const QFont& v) { font_ = v; }
    const QColor& backColor() const { return backColor_; }
    void setBackColor(const QColor& v) { backColor_ = v; }
    bool cumulative() const { return cumulative_; }
    void setCumulative(bool v) { cumulative_ = v; }

    // Clears the whole paint device with backColor() (Graphics.Clear) and draws into drawingRectangle.
    void draw(QPainter& g, const QRectF& drawingRectangle);

private:
    int noOfBins() const { return static_cast<int>(std::ceil((endValue_ - startValue_) / binWidth_)); }
    std::vector<int> createBins() const;

    std::vector<double> histogramData_{1.0, 2.0, 3.0, 5.0, 9.0};
    ColorRangePtr colorRange_;
    double barSpacing_ = 0.0;
    std::optional<QPen> barBorderPen_;
    double startValue_ = 0.0;
    double endValue_ = 10.0;
    double binWidth_ = 2.0;
    numeric::ScaleCreatorBasePtr xAxisScaleCreator_;
    numeric::NumericConverterPtr xAxisNumericConverter_;
    QPen borderPen_;
    QPen gridPen_;
    QColor fontColor_ = Qt::black;
    QColor histogramBackColor_ = Qt::white;
    QString xAxisCaption_;
    QString yAxisCaption_;
    bool includeOutOfRangeValues_ = false;
    QFont font_;
    QColor backColor_ = QColor(240, 240, 240);  // SystemColors.Control
    bool cumulative_ = false;
    bool adaptiveYAxisDecimals_ = false;
};

}  // namespace fr
