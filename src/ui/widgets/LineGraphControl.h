// Port of QuickRoute.Controls.LineGraphControl: shows a fr::LineGraph (attribute vs time/distance) with a hover
// haircross, and reports the route location under the mouse.
//
// FastRoute: the C# events GraphMouseHover/Down/Up (Canvas.RouteMouseHoverEventArgs) are Qt signals carrying
// the parameterized location (nullopt = none) and the "is close" flag. Draw() = repaint (update()).
#pragma once

#include "core/Foundation.h"
#include "core/Fwd.h"

#include <QImage>
#include <QWidget>

#include <optional>

namespace fr::ui {

class LineGraphControl : public QWidget {
    Q_OBJECT
public:
    explicit LineGraphControl(QWidget* parent = nullptr);

    const LineGraphPtr& graph() const { return graph_; }
    void setGraph(const LineGraphPtr& v) { graph_ = v; }

    std::optional<double> hoverXValue() const { return hoverXValue_; }
    void setHoverXValue(std::optional<double> v);

    // Renders the graph into the cached bitmap (call after changing/recalculating the graph).
    void create();
    // Repaints the control (graph bitmap + hover haircross).
    void draw();
    // Draws the control's content (graph bitmap + hover haircross) with the given painter.
    void draw(QPainter& g);

signals:
    void graphMouseHover(const fr::OptPL& parameterizedLocation, bool isClose);
    void graphMouseDown(const fr::OptPL& parameterizedLocation, bool isClose);
    void graphMouseUp(const fr::OptPL& parameterizedLocation, bool isClose);

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    OptPL getParameterizedLocationFromMouseLocation(int x) const;
    void handleMouseButton(int x, bool down);

    LineGraphPtr graph_;
    QImage graphBitmap_;
    std::optional<double> hoverXValue_;
};

}  // namespace fr::ui
