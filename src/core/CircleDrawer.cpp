#include "core/CircleDrawer.h"

#include "core/SettingsJson.h"

#include <QPainter>
#include <QPen>

namespace fr {

CircleDrawer::CircleDrawer(const QColor& color, double radius, double lineWidth)
    : color_(color), radius_(radius), lineWidth_(lineWidth) {}

void CircleDrawer::draw(QPainter& g, const PointD& p, double zoom) const {
    g.save();
    g.setRenderHint(QPainter::Antialiasing, true);
    // GDI+ DrawEllipse: the pen is centred on the outline, like QPainter. Float casts as in the original.
    QPen pen(color_);
    pen.setWidthF(static_cast<float>(zoom * lineWidth_));
    g.setPen(pen);
    g.setBrush(Qt::NoBrush);
    const double r = zoom * (radius_ - lineWidth_ / 2.0);
    g.drawEllipse(QRectF(static_cast<float>(p.x - r), static_cast<float>(p.y - r), static_cast<float>(2.0 * r),
                         static_cast<float>(2.0 * r)));
    g.restore();
}

IMarkerDrawerPtr CircleDrawer::copy() const { return std::make_shared<CircleDrawer>(*this); }

QJsonObject CircleDrawer::toJson() const {
    QJsonObject o;
    o["type"] = "CircleDrawer";
    o["color"] = json::fromColor(color_);
    o["radius"] = radius_;
    o["lineWidth"] = lineWidth_;
    return o;
}

CircleDrawerPtr CircleDrawer::fromJson(const QJsonObject& o) {
    return std::make_shared<CircleDrawer>(json::toColor(o.value("color"), QColor(0, 0, 0)), json::toDouble(o, "radius", 8.0),
                                          json::toDouble(o, "lineWidth", 2.0));
}

}  // namespace fr
