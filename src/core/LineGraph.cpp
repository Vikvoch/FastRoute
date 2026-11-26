#include "core/LineGraph.h"

#include "core/ColorRange.h"
#include "core/ConvertUtil.h"
#include "core/Gradient.h"
#include "core/LapCollection.h"
#include "core/Route.h"
#include "core/RouteLineSettings.h"
#include "core/RouteSegment.h"
#include "core/Session.h"
#include "core/SessionSettings.h"
#include "core/numeric/DoubleScaleCreator.h"
#include "core/numeric/TimeConverter.h"
#include "core/numeric/TimeScaleCreator.h"

#include <QFontMetricsF>
#include <QPainter>
#include <QPainterPath>

namespace fr {

namespace {
double attr(const Waypoint& w, WaypointAttribute a) {
    const auto it = w.attributes().find(a);
    return it != w.attributes().end() ? it->second.value_or(0.0) : 0.0;
}
bool hasAttr(const Waypoint& w, WaypointAttribute a) {
    const auto it = w.attributes().find(a);
    return it != w.attributes().end() && it->second.has_value();
}
// Graphics.MeasureString
QSizeF measure(const QFontMetricsF& fm, const QString& s) { return QSizeF(fm.horizontalAdvance(s), fm.height()); }
// Graphics.DrawString(s, font, brush, point)
void drawString(QPainter& g, const QString& s, const QPointF& p) { g.drawText(QRectF(p, QSizeF(100000, 10000)), Qt::AlignLeft | Qt::AlignTop, s); }
}  // namespace

LineGraph::LineGraph()
    : font_(QStringLiteral("Microsoft Sans Serif") /* GDI+ maps "MS Sans Serif" to this TrueType font */),
      borderPen_(QColor(Qt::black), 1.0),
      gridPen_(colorFromArgb(128, 128, 128, 128), 1.0),
      linePen_(colorFromArgb(192, 0, 0, 0), 1.5),
      lapPen_(colorFromArgb(128, 0, 0, 255), 1.5) {
    font_.setPointSizeF(8.25);
}

void LineGraph::calculate() {
    pointsList_.clear();
    hasPoints_ = true;
    const Route& route = *session_->route();
    const DateTime t0 = route.getTimeFromParameterizedLocation(startPL_);
    const DateTime t1 = route.getTimeFromParameterizedLocation(endPL_);
    const WaypointAttribute ya = yAxisAttribute_;
    for (const auto& segment : route.segments()) {
        const auto& wps = segment->waypoints();
        std::vector<LineGraphPoint> list;
        for (size_t i = 0; i < wps.size(); i++) {
            const Waypoint* previous = i > 0 ? wps[i - 1].get() : nullptr;
            const Waypoint& current = *wps[i];
            const Waypoint* next = i + 1 < wps.size() ? wps[i + 1].get() : nullptr;
            if (!(current.time() >= t0) || !(current.time() <= t1)) continue;
            LineGraphPoint p(getXValue(current), getYValue(current),
                             i == 0 ? LineGraphPointType::Start : (i == wps.size() - 1 ? LineGraphPointType::End : LineGraphPointType::Intermediate));
            std::vector<LineGraphPoint> before, after;
            if (previous) {
                if (yAxisAttributeIsMapReadingAttribute() && current.mapReadingState() == MapReadingState::StartReading) {
                    before.emplace_back(p.x, 0.0, LineGraphPointType::Intermediate);
                } else if (!hasAttr(*previous, ya) && hasAttr(current, ya)) {
                    const double x = (getXValue(*previous) + p.x) / 2.0;
                    before.emplace_back(x, 0.0, LineGraphPointType::Intermediate);
                    before.emplace_back(x, p.y, LineGraphPointType::Intermediate);
                }
            }
            if (next) {
                if (yAxisAttributeIsMapReadingAttribute() && current.mapReadingState() == MapReadingState::EndReading) {
                    after.emplace_back(p.x, 0.0, LineGraphPointType::Intermediate);
                } else if (!hasAttr(*next, ya) && hasAttr(current, ya)) {
                    const double x = (getXValue(*next) + p.x) / 2.0;
                    after.emplace_back(x, p.y, LineGraphPointType::Intermediate);
                    after.emplace_back(x, 0.0, LineGraphPointType::Intermediate);
                }
            }
            list.insert(list.end(), before.begin(), before.end());
            list.push_back(p);
            list.insert(list.end(), after.begin(), after.end());
        }
        if (!list.empty()) {
            list.front().setType(LineGraphPointType::Start);
            list.back().setType(LineGraphPointType::End);
            pointsList_.push_back(list);
        }
    }
    bool first = true;
    for (const auto& points : pointsList_) {
        for (const auto& item : points) {
            if (first || item.x < xAxisMinValue_) xAxisMinValue_ = item.x;
            if (first || item.x > xAxisMaxValue_) xAxisMaxValue_ = item.x;
            first = false;
        }
    }
}

double LineGraph::getYValue(const Waypoint& w) const {
    switch (yAxisAttribute_) {
        case WaypointAttribute::Speed: return attr(w, WaypointAttribute::Speed);
        case WaypointAttribute::HeartRate: return attr(w, WaypointAttribute::HeartRate);
        case WaypointAttribute::Altitude: return attr(w, WaypointAttribute::Altitude);
        case WaypointAttribute::DirectionDeviationToNextLap: return attr(w, WaypointAttribute::DirectionDeviationToNextLap);
        case WaypointAttribute::MapReadingDuration: return attr(w, WaypointAttribute::MapReadingDuration);
        default: return ConvertUtil::toPace(attr(w, WaypointAttribute::Speed)).totalSeconds();
    }
}

double LineGraph::getXValue(const Waypoint& w) const {
    switch (xAxisAttribute_) {
        case DomainAttribute::ElapsedTime: return attr(w, WaypointAttribute::ElapsedTime);
        case DomainAttribute::Distance: return attr(w, WaypointAttribute::Distance);
        default: return static_cast<double>(w.time().toLocalTime().ticks()) / 10000000.0;
    }
}

void LineGraph::draw(QPainter& g, const QRectF& drawingRectangle) {
    if (!yAxisNumericConverter_ || !yAxisScaleCreator_) return;
    g.save();
    g.setRenderHint(QPainter::Antialiasing, true);
    g.setRenderHint(QPainter::TextAntialiasing, true);
    g.setFont(font_);
    const QFontMetricsF fm(font_, g.device());
    const QSizeF sizeF = measure(fm, xAxisCaption_);
    const QSizeF sizeF2 = measure(fm, yAxisCaption_);
    switch (xAxisAttribute_) {
        case DomainAttribute::TimeOfDay:
            xAxisNumericConverter_ = std::make_shared<numeric::TimeConverter>(numeric::TimeConverter::TimeConverterType::TimeOfDay);
            xAxisScaleCreator_ = std::make_shared<numeric::TimeScaleCreator>(xAxisMinValue_, xAxisMaxValue_, 15, false);
            break;
        case DomainAttribute::ElapsedTime:
            xAxisNumericConverter_ = std::make_shared<numeric::TimeConverter>(numeric::TimeConverter::TimeConverterType::ElapsedTime);
            xAxisScaleCreator_ = std::make_shared<numeric::TimeScaleCreator>(xAxisMinValue_, xAxisMaxValue_, 15, false);
            break;
        case DomainAttribute::Distance:
            xAxisNumericConverter_ = std::make_shared<numeric::NumericConverter>();
            xAxisScaleCreator_ = std::make_shared<numeric::DoubleScaleCreator>(xAxisMinValue_, xAxisMaxValue_, 15, false);
            break;
    }
    QSizeF xLabelSize(0, 0);
    for (int i = 0; i < xAxisScaleCreator_->noOfMarkers(); i++) {
        const QSizeF s = measure(fm, xAxisNumericConverter_->toString(xAxisScaleCreator_->markerValue(i)));
        xLabelSize = QSizeF(std::max(xLabelSize.width(), s.width()), std::max(xLabelSize.height(), s.height()));
    }
    QSizeF yLabelSize(0, 0);
    for (int j = 0; j < yAxisScaleCreator_->noOfMarkers(); j++) {
        const QSizeF s = measure(fm, yAxisNumericConverter_->toString(yAxisScaleCreator_->markerValue(j)));
        yLabelSize = QSizeF(std::max(yLabelSize.width(), s.width()), std::max(yLabelSize.height(), s.height()));
    }
    const float num3 = std::max(static_cast<float>(1.5 * sizeF2.height() + yLabelSize.width()), static_cast<float>(xLabelSize.width() / 2.0));
    const int w = static_cast<int>(drawingRectangle.width() - num3 - xLabelSize.width() / 2.0 - 1.0);
    const int h = static_cast<int>(drawingRectangle.height() - yLabelSize.height() / 2.0 - xLabelSize.height() - sizeF.height() - 1.0);
    graphDrawingRectangle_ = QRect(static_cast<int>(drawingRectangle.left() + num3), static_cast<int>(drawingRectangle.top() + yLabelSize.height() / 2.0),
                                   std::max(w, 1), std::max(h, 1));
    const QRect& r = graphDrawingRectangle_;
    g.fillRect(r, lineGraphBackgroundBrush_);

    for (int k = 0; k < xAxisScaleCreator_->noOfMarkers(); k++) {
        const double v = xAxisScaleCreator_->markerValue(k);
        const int x = static_cast<int>(std::nearbyint(valueToX(v)));
        const QString text = xAxisNumericConverter_->toString(v);
        const QSizeF s = measure(fm, text);
        g.setPen(fontColor_);
        drawString(g, text, QPointF(x - s.width() / 2.0, rectBottom()));
        g.setPen(gridPen_);
        g.drawLine(QPoint(x, r.top()), QPoint(x, rectBottom()));
    }
    for (int l = 0; l < yAxisScaleCreator_->noOfMarkers(); l++) {
        const double v = yAxisScaleCreator_->markerValue(l);
        const int y = static_cast<int>(std::nearbyint(valueToY(v)));
        const QString text = yAxisNumericConverter_->toString(v);
        const QSizeF s = measure(fm, text);
        g.setPen(fontColor_);
        drawString(g, text, QPointF(r.left() - s.width(), y - yLabelSize.height() / 2.0));
        g.setPen(gridPen_);
        g.drawLine(QPoint(r.left(), y), QPoint(rectRight(), y));
    }
    g.setPen(fontColor_);
    drawString(g, xAxisCaption_, QPointF(r.left() + (r.width() - sizeF.width()) / 2.0, rectBottom() + sizeF.height()));
    const QPointF point2(r.left() - 3.0 * sizeF2.height(), rectBottom() - (r.height() - sizeF2.width()) / 2.0);
    g.save();
    g.translate(point2);
    g.rotate(-90.0);
    g.translate(-point2);
    drawString(g, yAxisCaption_, point2);
    g.restore();

    std::vector<QPolygonF> lines;
    if (hasPoints_) {
        for (const auto& points : pointsList_) {
            QPolygonF poly;
            poly << QPointF(valueToX(points.front().x), rectBottom());
            for (const auto& item : points) poly << QPointF(valueToX(item.x), valueToY(item.y));
            poly << QPointF(valueToX(points.back().x), rectBottom());
            lines.push_back(poly);
            QPainterPath path;
            path.addPolygon(poly);
            path.closeSubpath();
            g.setClipPath(path);
            const RouteLineSettings& rls = *session_->settings()->routeLineSettingsCollection().at(yAxisAttribute_);
            QImage bitmap(32, r.height(), QImage::Format_ARGB32_Premultiplied);
            bitmap.fill(Qt::transparent);
            {
                QPainter bg(&bitmap);
                const ColorRange& cr = *rls.colorRange();
                double range = cr.endValue() - cr.startValue();
                if (range == 0.0) range = 1E-05;
                cr.gradient()->draw(bg, QRect(0, 0, bitmap.width(), bitmap.height()), (yAxisMinValue_ - cr.startValue()) / range,
                                    1.0 + (yAxisMaxValue_ - cr.endValue()) / range, Gradient::Direction::ReverseVertical);
            }
            for (int m = 0; m < r.width(); m += bitmap.width()) g.drawImage(r.left() + m, r.top(), bitmap);
        }
    }
    g.setClipRect(r);
    const Route& route = *session_->route();
    for (const LapPtr& lap : *session_->laps()) {
        double value = 0.0;
        switch (xAxisAttribute_) {
            case DomainAttribute::TimeOfDay: value = static_cast<double>(lap->time().toLocalTime().ticks()) / 10000000.0; break;
            case DomainAttribute::ElapsedTime:
            case DomainAttribute::Distance: {
                const OptPL pl = route.getParameterizedLocationFromTime(lap->time());
                const WaypointAttribute a = xAxisAttribute_ == DomainAttribute::ElapsedTime ? WaypointAttribute::ElapsedTime : WaypointAttribute::Distance;
                value = pl ? route.getAttributeFromParameterizedLocation(a, *pl).value_or(0.0) : 0.0;
                break;
            }
        }
        const int x = static_cast<int>(std::nearbyint(valueToX(value)));
        g.setPen(lapPen_);
        g.drawLine(x, r.top(), x, rectBottom());
    }
    g.setPen(linePen_);
    g.setBrush(Qt::NoBrush);
    for (const auto& line : lines) g.drawPolyline(line);
    g.setClipping(false);
    g.setPen(borderPen_);
    g.drawRect(r);
    g.restore();
}

float LineGraph::valueToX(double value) const {
    if (xAxisMaxValue_ == xAxisMinValue_) return 0.0f;
    return static_cast<float>(graphDrawingRectangle_.left()) +
           static_cast<float>((value - xAxisMinValue_) / (xAxisMaxValue_ - xAxisMinValue_)) * static_cast<float>(graphDrawingRectangle_.width());
}

float LineGraph::valueToY(double value) const {
    if (yAxisMaxValue_ == yAxisMinValue_) return 0.0f;
    return static_cast<float>(rectBottom()) -
           static_cast<float>((value - yAxisMinValue_) / (yAxisMaxValue_ - yAxisMinValue_)) * static_cast<float>(graphDrawingRectangle_.height());
}

double LineGraph::xToValue(int x) const {
    if (graphDrawingRectangle_.width() == 0) return 0.0;
    return xAxisMinValue_ + (static_cast<double>(x) - graphDrawingRectangle_.left()) / graphDrawingRectangle_.width() * (xAxisMaxValue_ - xAxisMinValue_);
}

double LineGraph::yToValue(int y) const {
    if (graphDrawingRectangle_.height() == 0) return yAxisMinValue_;
    return yAxisMinValue_ + (static_cast<double>(rectBottom()) - y) / graphDrawingRectangle_.height() * (yAxisMaxValue_ - yAxisMinValue_);
}

double LineGraph::getYValueFromXValue(double xValue) const {
    if (!hasPoints_) return 0.0;
    const LineGraphPoint* p0 = nullptr;
    const LineGraphPoint* p1 = nullptr;
    for (const auto& points : pointsList_) {
        for (const auto& item : points) {
            if (item.x <= xValue && (!p0 || item.x >= p0->x)) p0 = &item;
            if (item.x >= xValue && (!p1 || item.x < p1->x)) p1 = &item;
        }
    }
    if (!p0 || !p1) return 0.0;
    if (p0->x == p1->x) return p0->y;
    return p0->y + (xValue - p0->x) / (p1->x - p0->x) * (p1->y - p0->y);
}

}  // namespace fr
