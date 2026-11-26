#include "core/numeric/ScaleCreatorBase.h"

#include <cmath>

namespace fr::numeric {

void ScaleCreatorBase::computeMarkers(double minValue, double maxValue, bool adjustStartAndEndValues) {
    if (adjustStartAndEndValues) {
        scaleStartValue_ = std::floor(minValue / markerInterval_) * markerInterval_;
        scaleEndValue_ = std::ceil(maxValue / markerInterval_) * markerInterval_;
        firstMarkerValue_ = scaleStartValue_;
        lastMarkerValue_ = scaleEndValue_;
        noOfMarkers_ = static_cast<int>((lastMarkerValue_ - firstMarkerValue_) / markerInterval_) + 1;
        return;
    }
    scaleStartValue_ = minValue;
    scaleEndValue_ = maxValue;
    firstMarkerValue_ = std::floor(minValue / markerInterval_) * markerInterval_;
    if (firstMarkerValue_ < minValue) firstMarkerValue_ += markerInterval_;
    lastMarkerValue_ = std::ceil(maxValue / markerInterval_) * markerInterval_;
    if (lastMarkerValue_ > maxValue) lastMarkerValue_ -= markerInterval_;
    noOfMarkers_ = static_cast<int>((lastMarkerValue_ - firstMarkerValue_) / markerInterval_) + 1;
}

}  // namespace fr::numeric
