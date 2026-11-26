// Port of QuickRoute.BusinessEntities.Numeric.IntScaleCreator.
#pragma once

#include "core/numeric/ScaleCreatorBase.h"

namespace fr::numeric {

class IntScaleCreator : public ScaleCreatorBase {
public:
    IntScaleCreator(int minValue, int maxValue, int maxNoOfMarkers, bool adjustStartAndEndValues);
};

}  // namespace fr::numeric
