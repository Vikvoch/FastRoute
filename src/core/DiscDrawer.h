// Port of QuickRoute.BusinessEntities.DiscDrawer.
#pragma once

#include "core/IMarkerDrawer.h"

#include <QColor>

namespace fr {

class DiscDrawer : public IMarkerDrawer {
public:
    DiscDrawer(const QColor& color, double radius);

    const QColor& color() const { return color_; }
    void setColor(const QColor& v) { color_ = v; }
    double radius() const { return radius_; }
    void setRadius(double v) { radius_ = v; }

    void draw(QPainter& g, const PointD& p, double zoom) const override;
    IMarkerDrawerPtr copy() const override;
    QJsonObject toJson() const override;
    static DiscDrawerPtr fromJson(const QJsonObject& o);

private:
    QColor color_ = QColor(0, 0, 0);
    double radius_ = 8.0;
};

}  // namespace fr
