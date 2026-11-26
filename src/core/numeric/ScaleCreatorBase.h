// Port of QuickRoute.BusinessEntities.Numeric.ScaleCreatorBase (+ DoubleScaleCreator, IntScaleCreator,
// TimeScaleCreator in their own headers).
#pragma once

#include "core/Fwd.h"

namespace fr::numeric {

class ScaleCreatorBase {
public:
    virtual ~ScaleCreatorBase() = default;

    double scaleStartValue() const { return scaleStartValue_; }
    double scaleEndValue() const { return scaleEndValue_; }
    double markerInterval() const { return markerInterval_; }
    int noOfMarkers() const { return noOfMarkers_; }
    double firstMarkerValue() const { return firstMarkerValue_; }
    double lastMarkerValue() const { return lastMarkerValue_; }

    double markerValue(int index) const { return firstMarkerValue_ + static_cast<double>(index) * markerInterval_; }

protected:
    // Shared tail of all three creators' constructors (identical code in the original).
    void computeMarkers(double minValue, double maxValue, bool adjustStartAndEndValues);

    double scaleStartValue_ = 0.0;
    double scaleEndValue_ = 1.0;
    double markerInterval_ = 0.1;
    int noOfMarkers_ = 11;
    double firstMarkerValue_ = 0.0;
    double lastMarkerValue_ = 1.0;
};

}  // namespace fr::numeric
