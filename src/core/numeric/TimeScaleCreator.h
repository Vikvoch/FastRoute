// Port of QuickRoute.BusinessEntities.Numeric.TimeScaleCreator.
#pragma once

#include "core/numeric/ScaleCreatorBase.h"

namespace fr::numeric {

class TimeScaleCreator : public ScaleCreatorBase {
public:
    TimeScaleCreator(double minValue, double maxValue, int maxNoOfMarkers, bool adjustStartAndEndValues);
};

}  // namespace fr::numeric
