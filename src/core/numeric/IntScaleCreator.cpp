#include "core/numeric/IntScaleCreator.h"

#include <cmath>
#include <cstdlib>

namespace fr::numeric {

IntScaleCreator::IntScaleCreator(int minValue, int maxValue, int maxNoOfMarkers, bool adjustStartAndEndValues) {
    if (maxNoOfMarkers < 2) maxNoOfMarkers = 2;
    int range = std::abs(maxValue - minValue);
    if (range == 0) range = 1;
    // Integer division, as in the original.
    const double rawInterval = static_cast<double>(range / (maxNoOfMarkers - 1));
    const int exponent = static_cast<int>(std::floor(std::log10(rawInterval)));
    const double mantissa = rawInterval / std::pow(10.0, exponent);
    if (mantissa <= 2.0)
        markerInterval_ = 2.0 * std::pow(10.0, exponent);
    else if (mantissa <= 5.0)
        markerInterval_ = 5.0 * std::pow(10.0, exponent);
    else
        markerInterval_ = 10.0 * std::pow(10.0, exponent);
    computeMarkers(static_cast<double>(minValue), static_cast<double>(maxValue), adjustStartAndEndValues);
}

}  // namespace fr::numeric
