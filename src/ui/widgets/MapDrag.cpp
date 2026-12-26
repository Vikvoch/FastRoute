#include "ui/widgets/MapDrag.h"

namespace fr::ui {

MapDrag::MapDrag(QObject* parent) : QObject(parent) { connect(&clock_, &FrameClock::tick, this, &MapDrag::apply); }

void MapDrag::begin(Qt::MouseButton button, const QPointF& mouse, const QPointF& view) {
    button_ = button;
    startMouse_ = mouse_ = mouse;
    startView_ = view;
    changed_ = false;
    clock_.start();
}

void MapDrag::moveTo(const QPointF& mouse) {
    if (!isActive() || mouse == mouse_) return;
    mouse_ = mouse;
    changed_ = true;
}

void MapDrag::end() {
    clock_.stop();
    apply();
    button_ = Qt::NoButton;
}

void MapDrag::viewChanged(const QPointF& view) {
    startMouse_ = mouse_;
    startView_ = view;
    changed_ = false;
}

void MapDrag::apply() {
    if (!isActive() || !changed_) return;
    changed_ = false;
    emit moved(startView_ - (mouse_ - startMouse_));
}

}  // namespace fr::ui
