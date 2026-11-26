// Port of QuickRoute.BusinessEntities.GradientColorEntry.
#pragma once

#include "core/Fwd.h"

#include <QColor>

namespace fr {

class GradientColorEntry {
public:
    GradientColorEntry(const QColor& color, double location) : color_(color), location_(location) {}

    const QColor& color() const { return color_; }
    void setColor(const QColor& v) { color_ = v; }
    double location() const { return location_; }
    void setLocation(double v) { location_ = v; }

    // Math.Sign(location - other.Location)
    int compareTo(const GradientColorEntry& other) const {
        const double d = location_ - other.location_;
        return d > 0.0 ? 1 : (d < 0.0 ? -1 : 0);
    }

    GradientColorEntryPtr copy() const { return std::make_shared<GradientColorEntry>(*this); }

private:
    QColor color_;
    double location_ = 0.0;
};

}  // namespace fr
