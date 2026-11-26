// Port of QuickRoute.BusinessEntities.CircleDrawer.
#pragma once

#include "core/IMarkerDrawer.h"

#include <QColor>

namespace fr {

class CircleDrawer : public IMarkerDrawer {
public:
    CircleDrawer(const QColor& color, double radius, double lineWidth);

    const QColor& color() const { return color_; }
    void setColor(const QColor& v) { color_ = v; }
    double radius() const { return radius_; }
    void setRadius(double v) { radius_ = v; }
    double lineWidth() const { return lineWidth_; }
    void setLineWidth(double v) { lineWidth_ = v; }

    void draw(QPainter& g, const PointD& p, double zoom) const override;
    IMarkerDrawerPtr copy() const override;
    QJsonObject toJson() const override;
    static CircleDrawerPtr fromJson(const QJsonObject& o);

private:
    QColor color_ = QColor(0, 0, 0);
    double radius_ = 8.0;
    double lineWidth_ = 2.0;
};

}  // namespace fr
