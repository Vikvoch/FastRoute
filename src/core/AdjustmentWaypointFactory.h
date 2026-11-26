// Port of QuickRoute.BusinessEntities.AdjustmentWaypointFactory.
#pragma once

#include "core/DefaultAdjustedWaypointCreator.h"
#include "core/Fwd.h"

#include <memory>

namespace fr {

class AdjustmentWaypointFactory {
public:
    AdjustmentWaypointFactory() = delete;
    static IAdjustedWaypointCreatorPtr create() { return std::make_shared<DefaultAdjustedWaypointCreator>(); }
};

}  // namespace fr
