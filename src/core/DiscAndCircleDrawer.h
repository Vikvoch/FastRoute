// Port of QuickRoute.BusinessEntities.DiscAndCircleDrawer.
#pragma once

#include "core/IMarkerDrawer.h"

#include <QColor>

namespace fr {

class DiscAndCircleDrawer : public IMarkerDrawer {
public:
    DiscAndCircleDrawer(const QColor& innerColor, double innerRadius, const QColor& outerColor, double outerRadius,
                        double outerLineWidth);

    const QColor& innerColor() const { return innerColor_; }
    void setInnerColor(const QColor& v) { innerColor_ = v; }
    double innerRadius() const { return innerRadius_; }
    void setInnerRadius(double v) { innerRadius_ = v; }
    double outerRadius() const { return outerRadius_; }
    void setOuterRadius(double v) { outerRadius_ = v; }
    const QColor& outerColor() const { return outerColor_; }
    void setOuterColor(const QColor& v) { outerColor_ = v; }
    double outerLineWidth() const { return outerLineWidth_; }
    void setOuterLineWidth(double v) { outerLineWidth_ = v; }

    void draw(QPainter& g, const PointD& p, double zoom) const override;
    IMarkerDrawerPtr copy() const override;
    QJsonObject toJson() const override;
    static DiscAndCircleDrawerPtr fromJson(const QJsonObject& o);

private:
    QColor innerColor_ = QColor(0, 0, 0);
    double innerRadius_ = 8.0;
    double outerRadius_ = 12.0;
    QColor outerColor_ = QColor(255, 0, 0);
    double outerLineWidth_ = 2.0;
};

}  // namespace fr
