// FastRoute: moving the map with a mouse button held down. Mouse movements are only noted; the map is moved once per refresh
// of the display to where the mouse is then, always calculated from where the drag began.
#pragma once

#include "ui/widgets/FrameClock.h"

#include <QObject>
#include <QPointF>

namespace fr::ui {

class MapDrag : public QObject {
    Q_OBJECT
public:
    explicit MapDrag(QObject* parent = nullptr);

    // `view` is the upper left corner of the visible part of the map, in the same units as the mouse position.
    void begin(Qt::MouseButton button, const QPointF& mouse, const QPointF& view);
    void moveTo(const QPointF& mouse);
    // Moves the map to the last position first.
    void end();
    // Moves the map to the last position now. Call it before changing the view during a drag.
    void apply();
    // The view was changed by something else during the drag (wheel, zoom): goes on from there.
    void viewChanged(const QPointF& view);

    bool isActive() const { return button_ != Qt::NoButton; }
    Qt::MouseButton button() const { return button_; }

signals:
    void moved(const QPointF& view);

private:
    FrameClock clock_;
    Qt::MouseButton button_ = Qt::NoButton;
    QPointF startMouse_, startView_, mouse_;
    bool changed_ = false;
};

}  // namespace fr::ui
