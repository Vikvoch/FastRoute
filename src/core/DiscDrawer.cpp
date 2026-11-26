#include "core/DiscDrawer.h"

#include "core/SettingsJson.h"

#include <QPainter>

namespace fr {

DiscDrawer::DiscDrawer(const QColor& color, double radius) : color_(color), radius_(radius) {}

void DiscDrawer::draw(QPainter& g, const PointD& p, double zoom) const {
    g.save();
    g.setRenderHint(QPainter::Antialiasing, true);
    g.setPen(Qt::NoPen);
    g.setBrush(QBrush(color_));
    g.drawEllipse(QRectF(static_cast<float>(p.x - zoom * radius_), static_cast<float>(p.y - zoom * radius_),
                         static_cast<float>(2.0 * zoom * radius_), static_cast<float>(2.0 * zoom * radius_)));
    g.restore();
}

IMarkerDrawerPtr DiscDrawer::copy() const { return std::make_shared<DiscDrawer>(*this); }

QJsonObject DiscDrawer::toJson() const {
    QJsonObject o;
    o["type"] = "DiscDrawer";
    o["color"] = json::fromColor(color_);
    o["radius"] = radius_;
    return o;
}

DiscDrawerPtr DiscDrawer::fromJson(const QJsonObject& o) {
    return std::make_shared<DiscDrawer>(json::toColor(o.value("color"), QColor(0, 0, 0)), json::toDouble(o, "radius", 8.0));
}

}  // namespace fr
