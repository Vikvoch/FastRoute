#include "core/DiscAndCircleDrawer.h"

#include "core/SettingsJson.h"

#include <QPainter>
#include <QPen>

namespace fr {

DiscAndCircleDrawer::DiscAndCircleDrawer(const QColor& innerColor, double innerRadius, const QColor& outerColor,
                                         double outerRadius, double outerLineWidth)
    : innerColor_(innerColor),
      innerRadius_(innerRadius),
      outerRadius_(outerRadius),
      outerColor_(outerColor),
      outerLineWidth_(outerLineWidth) {}

void DiscAndCircleDrawer::draw(QPainter& g, const PointD& p, double zoom) const {
    g.save();
    g.setRenderHint(QPainter::Antialiasing, true);
    // FillEllipse (inner disc)
    g.setPen(Qt::NoPen);
    g.setBrush(QBrush(innerColor_));
    g.drawEllipse(QRectF(static_cast<float>(p.x - zoom * innerRadius_), static_cast<float>(p.y - zoom * innerRadius_),
                         static_cast<float>(2.0 * zoom * innerRadius_), static_cast<float>(2.0 * zoom * innerRadius_)));
    // DrawEllipse (outer circle); the pen is centred on the outline like GDI+.
    QPen pen(outerColor_);
    pen.setWidthF(static_cast<float>(zoom * outerLineWidth_));
    g.setPen(pen);
    g.setBrush(Qt::NoBrush);
    const double r = zoom * (outerRadius_ - outerLineWidth_ / 2.0);
    g.drawEllipse(QRectF(static_cast<float>(p.x - r), static_cast<float>(p.y - r), static_cast<float>(2.0 * r),
                         static_cast<float>(2.0 * r)));
    g.restore();
}

IMarkerDrawerPtr DiscAndCircleDrawer::copy() const { return std::make_shared<DiscAndCircleDrawer>(*this); }

QJsonObject DiscAndCircleDrawer::toJson() const {
    QJsonObject o;
    o["type"] = "DiscAndCircleDrawer";
    o["innerColor"] = json::fromColor(innerColor_);
    o["innerRadius"] = innerRadius_;
    o["outerColor"] = json::fromColor(outerColor_);
    o["outerRadius"] = outerRadius_;
    o["outerLineWidth"] = outerLineWidth_;
    return o;
}

DiscAndCircleDrawerPtr DiscAndCircleDrawer::fromJson(const QJsonObject& o) {
    return std::make_shared<DiscAndCircleDrawer>(
        json::toColor(o.value("innerColor"), QColor(0, 0, 0)), json::toDouble(o, "innerRadius", 8.0),
        json::toColor(o.value("outerColor"), QColor(255, 0, 0)), json::toDouble(o, "outerRadius", 12.0),
        json::toDouble(o, "outerLineWidth", 2.0));
}

}  // namespace fr
