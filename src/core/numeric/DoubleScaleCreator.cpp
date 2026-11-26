#include "core/numeric/DoubleScaleCreator.h"

#include <cmath>
#include <limits>

namespace fr::numeric {

DoubleScaleCreator::DoubleScaleCreator(double minValue, double maxValue, int maxNoOfMarkers, bool adjustStartAndEndValues) {
    if (maxNoOfMarkers < 2) maxNoOfMarkers = 2;
    double range = std::abs(maxValue - minValue);
    if (range == 0.0) range = std::numeric_limits<double>::denorm_min();  // double.Epsilon
    const double rawInterval = range / static_cast<double>(maxNoOfMarkers - 1);
    const int exponent = static_cast<int>(std::floor(std::log10(rawInterval)));
    const double mantissa = rawInterval / std::pow(10.0, exponent);
    if (mantissa <= 2.0)
        markerInterval_ = 2.0 * std::pow(10.0, exponent);
    else if (mantissa <= 5.0)
        markerInterval_ = 5.0 * std::pow(10.0, exponent);
    else
        markerInterval_ = 10.0 * std::pow(10.0, exponent);
    computeMarkers(minValue, maxValue, adjustStartAndEndValues);
}

}  // namespace fr::numeric
