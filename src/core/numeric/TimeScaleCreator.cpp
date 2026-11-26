#include "core/numeric/TimeScaleCreator.h"

#include <cmath>
#include <iterator>
#include <limits>

namespace fr::numeric {

namespace {
const double kValidMarkerIntervals[21] = {0.01,  0.02,  0.05,   0.1,    0.2,    0.5,    1.0,     2.0,     5.0,     15.0,   30.0,
                                          60.0,  120.0, 300.0,  900.0,  1800.0, 3600.0, 7200.0,  21600.0, 43200.0, 86400.0};
}

TimeScaleCreator::TimeScaleCreator(double minValue, double maxValue, int maxNoOfMarkers, bool adjustStartAndEndValues) {
    if (maxNoOfMarkers < 2) maxNoOfMarkers = 2;
    double range = std::abs(maxValue - minValue);
    if (range == 0.0) range = std::numeric_limits<double>::denorm_min();  // double.Epsilon
    const double rawInterval = range / static_cast<double>(maxNoOfMarkers - 1);
    markerInterval_ = kValidMarkerIntervals[std::size(kValidMarkerIntervals) - 1];
    for (double interval : kValidMarkerIntervals) {
        if (rawInterval < interval) {
            markerInterval_ = interval;
            break;
        }
    }
    computeMarkers(minValue, maxValue, adjustStartAndEndValues);
}

}  // namespace fr::numeric
