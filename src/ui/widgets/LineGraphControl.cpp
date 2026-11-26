#include "ui/widgets/LineGraphControl.h"

#include "core/DiscAndCircleDrawer.h"

#include <QMouseEvent>
#include <QPainter>

#include <algorithm>

#if __has_include("core/LineGraph.h")
#include "core/LineGraph.h"
#include "core/Route.h"
#include "core/Session.h"
#include "core/Waypoint.h"
#define FR_UI_HAVE_LINE_GRAPH 1
#endif

namespace fr::ui {

LineGraphControl::LineGraphControl(QWidget* parent) : QWidget(parent) {
    setMouseTracking(true);
    setAutoFillBackground(false);
#ifdef FR_UI_HAVE_LINE_GRAPH
    graph_ = std::make_shared<LineGraph>();
#endif
}

void LineGraphControl::setHoverXValue(std::optional<double> v) {
    hoverXValue_ = v;
    draw();
}

void LineGraphControl::draw() { update(); }

void LineGraphControl::paintEvent(QPaintEvent*) {
    QPainter g(this);
    draw(g);
}

void LineGraphControl::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    create();
    draw();
}

#ifdef FR_UI_HAVE_LINE_GRAPH

void LineGraphControl::create() {
    if (width() > 0 && height() > 0 && graph_) {
        graphBitmap_ = QImage(width(), height(), QImage::Format_ARGB32_Premultiplied);
        graphBitmap_.fill(palette().color(backgroundRole()));
        QPainter graphics(&graphBitmap_);
        graph_->draw(graphics, QRectF(0.0, 0.0, width(), height()));
    } else {
        graphBitmap_ = QImage();
    }
}

void LineGraphControl::draw(QPainter& g) {
    if (graphBitmap_.isNull()) return;
    g.drawImage(QPoint(0, 0), graphBitmap_);
    if (!graph_ || !hoverXValue_.has_value() || *hoverXValue_ < graph_->xAxisMinValue() || *hoverXValue_ > graph_->xAxisMaxValue()) return;

    static const QPen haircrossPen(colorFromArgb(128, QColor(Qt::red)), 1.0);
    static const DiscAndCircleDrawer haircrossMarker(colorFromArgb(192, QColor(Qt::red)), 4.0, colorFromArgb(192, QColor(Qt::black)), 6.0, 2.0);

    g.save();
    g.setRenderHint(QPainter::Antialiasing, true);
    const double hover = *hoverXValue_;
    const QPointF pointF(graph_->valueToX(hover), graph_->valueToY(graph_->getYValueFromXValue(hover)));
    QPoint pt(static_cast<int>(pointF.x()), static_cast<int>(pointF.y()));
    const auto rect = graph_->graphDrawingRectangle();
    const int top = static_cast<int>(rect.y());
    const int bottom = static_cast<int>(rect.y() + rect.height());  // .NET Rectangle.Bottom
    const int left = static_cast<int>(rect.x());
    const int right = static_cast<int>(rect.x() + rect.width());
    pt.setY(std::max(top, std::min(bottom, pt.y())));
    g.setPen(haircrossPen);
    g.drawLine(pt, QPoint(pt.x(), bottom));
    g.drawLine(QPoint(left, pt.y()), QPoint(right, pt.y()));
    haircrossMarker.draw(g, PointD(pt.x(), pt.y()), 1.0);
    g.restore();
}

OptPL LineGraphControl::getParameterizedLocationFromMouseLocation(int x) const {
    std::optional<double> num = graph_->xToValue(x);
    if (num.has_value() && (*num < graph_->xAxisMinValue() || *num > graph_->xAxisMaxValue())) num.reset();
    OptPL result;
    if (num.has_value() && graph_->session() && graph_->session()->route()) {
        const RoutePtr& route = graph_->session()->route();
        switch (graph_->xAxisAttribute()) {
            case DomainAttribute::TimeOfDay: {
                const DateTime time = DateTime(static_cast<int64_t>(*num * 10000000.0)).toUniversalTime();
                result = route->getParameterizedLocationFromTime(time, true);
                break;
            }
            case DomainAttribute::ElapsedTime: {
                // (long)num.Value * 10000000: whole seconds, like the original.
                const DateTime time = route->firstWaypoint()->time().addTicks(static_cast<int64_t>(*num) * 10000000LL);
                result = route->getParameterizedLocationFromTime(time);
                break;
            }
            case DomainAttribute::Distance:
                result = route->getParameterizedLocationFromDistance(*num);
                break;
        }
    }
    return result;
}

void LineGraphControl::mouseMoveEvent(QMouseEvent* event) {
    QWidget::mouseMoveEvent(event);
    if (!graph_ || !graph_->session()) return;
    const int x = static_cast<int>(event->position().x());
    hoverXValue_ = graph_->xToValue(x);
    const OptPL pl = getParameterizedLocationFromMouseLocation(x);
    if (!pl.has_value() ||
        (hoverXValue_.has_value() && (*hoverXValue_ < graph_->xAxisMinValue() || *hoverXValue_ > graph_->xAxisMaxValue())))
        hoverXValue_.reset();
    draw();
    emit graphMouseHover(pl, hoverXValue_.has_value());
}

void LineGraphControl::handleMouseButton(int x, bool down) {
    if (!graph_ || !graph_->session()) return;
    hoverXValue_ = graph_->xToValue(x);
    if (hoverXValue_.has_value() && *hoverXValue_ >= graph_->xAxisMinValue() && *hoverXValue_ <= graph_->xAxisMaxValue()) {
        const OptPL pl = getParameterizedLocationFromMouseLocation(x);
        if (!pl.has_value()) hoverXValue_.reset();
        draw();
        if (down)
            emit graphMouseDown(pl, hoverXValue_.has_value());
        else
            emit graphMouseUp(pl, hoverXValue_.has_value());
    }
}

#else  // FastRoute: core/LineGraph.h not available yet - the control shows an empty background.

void LineGraphControl::create() {
    if (width() > 0 && height() > 0) {
        graphBitmap_ = QImage(width(), height(), QImage::Format_ARGB32_Premultiplied);
        graphBitmap_.fill(palette().color(backgroundRole()));
    } else {
        graphBitmap_ = QImage();
    }
}

void LineGraphControl::draw(QPainter& g) {
    if (!graphBitmap_.isNull()) g.drawImage(QPoint(0, 0), graphBitmap_);
}

OptPL LineGraphControl::getParameterizedLocationFromMouseLocation(int) const { return std::nullopt; }

void LineGraphControl::mouseMoveEvent(QMouseEvent* event) { QWidget::mouseMoveEvent(event); }

void LineGraphControl::handleMouseButton(int, bool) {}

#endif

void LineGraphControl::mousePressEvent(QMouseEvent* event) {
    QWidget::mousePressEvent(event);
    handleMouseButton(static_cast<int>(event->position().x()), true);
}

void LineGraphControl::mouseReleaseEvent(QMouseEvent* event) {
    QWidget::mouseReleaseEvent(event);
    handleMouseButton(static_cast<int>(event->position().x()), false);
}

}  // namespace fr::ui
