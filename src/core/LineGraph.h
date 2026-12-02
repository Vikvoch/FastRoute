// Port of QuickRoute.BusinessEntities.LineGraph: the (non-UI) line graph of a waypoint attribute against time /
// elapsed time / distance, drawn with a QPainter (used by the main window's graph panel, ui::LineGraphControl).
//
// Usage (like the original): set session, startPL/endPL, x/y axis attributes, y axis min/max, y axis numeric
// converter and scale creator, captions; call calculate() (computes the points and the x axis range), then
// draw(painter, rect). The x axis converter / scale creator are (re)created by draw().
#pragma once

#include "core/DomainAttribute.h"
#include "core/Foundation.h"
#include "core/Fwd.h"
#include "core/LineGraphPoint.h"

#include <QColor>
#include <QFont>
#include <QPen>
#include <QRect>
#include <QRectF>

#include <vector>

class QPainter;

namespace fr {

class LineGraph {
public:
    LineGraph();

    const ParameterizedLocation& startPL() const { return startPL_; }
    void setStartPL(const ParameterizedLocation& v) { startPL_ = v; }
    const ParameterizedLocation& endPL() const { return endPL_; }
    void setEndPL(const ParameterizedLocation& v) { endPL_ = v; }
    const QString& xAxisCaption() const { return xAxisCaption_; }
    void setXAxisCaption(const QString& v) { xAxisCaption_ = v; }
    const QString& yAxisCaption() const { return yAxisCaption_; }
    void setYAxisCaption(const QString& v) { yAxisCaption_ = v; }
    const SessionPtr& session() const { return session_; }
    void setSession(const SessionPtr& v) { session_ = v; }
    DomainAttribute xAxisAttribute() const { return xAxisAttribute_; }
    void setXAxisAttribute(DomainAttribute v) { xAxisAttribute_ = v; }
    WaypointAttribute yAxisAttribute() const { return yAxisAttribute_; }
    void setYAxisAttribute(WaypointAttribute v) { yAxisAttribute_ = v; }
    double xAxisMinValue() const { return xAxisMinValue_; }
    void setXAxisMinValue(double v) { xAxisMinValue_ = v; }
    double xAxisMaxValue() const { return xAxisMaxValue_; }
    void setXAxisMaxValue(double v) { xAxisMaxValue_ = v; }
    const numeric::NumericConverterPtr& xAxisNumericConverter() const { return xAxisNumericConverter_; }
    void setXAxisNumericConverter(const numeric::NumericConverterPtr& v) { xAxisNumericConverter_ = v; }
    const numeric::ScaleCreatorBasePtr& xAxisScaleCreator() const { return xAxisScaleCreator_; }
    void setXAxisScaleCreator(const numeric::ScaleCreatorBasePtr& v) { xAxisScaleCreator_ = v; }
    double yAxisMinValue() const { return yAxisMinValue_; }
    void setYAxisMinValue(double v) { yAxisMinValue_ = v; }
    double yAxisMaxValue() const { return yAxisMaxValue_; }
    void setYAxisMaxValue(double v) { yAxisMaxValue_ = v; }
    const numeric::NumericConverterPtr& yAxisNumericConverter() const { return yAxisNumericConverter_; }
    void setYAxisNumericConverter(const numeric::NumericConverterPtr& v) { yAxisNumericConverter_ = v; }
    const numeric::ScaleCreatorBasePtr& yAxisScaleCreator() const { return yAxisScaleCreator_; }
    void setYAxisScaleCreator(const numeric::ScaleCreatorBasePtr& v) { yAxisScaleCreator_ = v; }
    // FastRoute: appearance, so the on-screen graph can follow the UI theme (defaults match QuickRoute).
    void setFont(const QFont& v) { font_ = v; }
    void setFontColor(const QColor& v) { fontColor_ = v; }
    void setBorderPen(const QPen& v) { borderPen_ = v; }
    void setGridPen(const QPen& v) { gridPen_ = v; }
    void setLinePen(const QPen& v) { linePen_ = v; }
    void setLapPen(const QPen& v) { lapPen_ = v; }
    void setBackgroundColor(const QColor& v) { lineGraphBackgroundBrush_ = v; }
    // Set by draw(); .NET Rectangle semantics (right = x + width, bottom = y + height).
    const QRect& graphDrawingRectangle() const { return graphDrawingRectangle_; }
    // FastRoute: the calculated points (one list per route segment).
    const std::vector<std::vector<LineGraphPoint>>& pointsList() const { return pointsList_; }

    void calculate();
    void draw(QPainter& g, const QRectF& drawingRectangle);
    float valueToX(double value) const;
    float valueToY(double value) const;
    double xToValue(int x) const;
    double yToValue(int y) const;
    double getYValueFromXValue(double xValue) const;

private:
    bool yAxisAttributeIsMapReadingAttribute() const { return yAxisAttribute_ == WaypointAttribute::MapReadingDuration; }
    double getYValue(const Waypoint& w) const;
    double getXValue(const Waypoint& w) const;
    int rectRight() const { return graphDrawingRectangle_.x() + graphDrawingRectangle_.width(); }
    int rectBottom() const { return graphDrawingRectangle_.y() + graphDrawingRectangle_.height(); }

    std::vector<std::vector<LineGraphPoint>> pointsList_;
    bool hasPoints_ = false;  // C# pointsList != null
    SessionPtr session_;
    DomainAttribute xAxisAttribute_ = DomainAttribute::TimeOfDay;
    double xAxisMinValue_ = 0.0;
    double xAxisMaxValue_ = 0.0;
    numeric::NumericConverterPtr xAxisNumericConverter_;
    numeric::ScaleCreatorBasePtr xAxisScaleCreator_;
    QString xAxisCaption_;
    WaypointAttribute yAxisAttribute_ = WaypointAttribute::Pace;
    double yAxisMinValue_ = 0.0;
    double yAxisMaxValue_ = 0.0;
    numeric::NumericConverterPtr yAxisNumericConverter_;
    numeric::ScaleCreatorBasePtr yAxisScaleCreator_;
    QString yAxisCaption_;
    QRect graphDrawingRectangle_;
    QFont font_;
    QPen borderPen_;
    QPen gridPen_;
    QPen linePen_;
    QPen lapPen_;
    QColor fontColor_ = Qt::black;
    QColor lineGraphBackgroundBrush_ = Qt::white;
    ParameterizedLocation startPL_;
    ParameterizedLocation endPL_;
};

}  // namespace fr
