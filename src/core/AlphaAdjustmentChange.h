// Port of QuickRoute.BusinessEntities.AlphaAdjustmentChange.
#pragma once

#include "core/Foundation.h"

#include <algorithm>

namespace fr {

class AlphaAdjustmentChange {
public:
    // Like the original, the constructor does not clamp; the setter does.
    AlphaAdjustmentChange(const ParameterizedLocation& parameterizedLocation, double alphaAdjustment)
        : parameterizedLocation_(parameterizedLocation), alphaAdjustment_(alphaAdjustment) {}

    const ParameterizedLocation& parameterizedLocation() const { return parameterizedLocation_; }
    void setParameterizedLocation(const ParameterizedLocation& v) { parameterizedLocation_ = v; }
    double alphaAdjustment() const { return alphaAdjustment_; }
    void setAlphaAdjustment(double v) { alphaAdjustment_ = std::max(-1.0, std::min(1.0, v)); }

    int compareTo(const AlphaAdjustmentChange& other) const { return parameterizedLocation_.compareTo(other.parameterizedLocation_); }

private:
    ParameterizedLocation parameterizedLocation_;
    double alphaAdjustment_;
};

}  // namespace fr
