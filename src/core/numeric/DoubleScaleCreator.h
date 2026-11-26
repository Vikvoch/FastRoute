// Port of QuickRoute.BusinessEntities.Numeric.DoubleScaleCreator.
#pragma once

#include "core/numeric/ScaleCreatorBase.h"

namespace fr::numeric {

class DoubleScaleCreator : public ScaleCreatorBase {
public:
    DoubleScaleCreator(double minValue, double maxValue, int maxNoOfMarkers, bool adjustStartAndEndValues);
};

}  // namespace fr::numeric
