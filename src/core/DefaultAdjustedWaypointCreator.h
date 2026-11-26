// Port of QuickRoute.BusinessEntities.DefaultAdjustedWaypointCreator.
#pragma once

#include "core/IAdjustedWaypointCreator.h"

namespace fr {

class DefaultAdjustedWaypointCreator : public IAdjustedWaypointCreator {
public:
    std::vector<AdjustedWaypointPtr> create(const AdjustedRoute& adjustedRoute, const ParameterizedLocation& startPL,
                                            const ParameterizedLocation& endPL, const Session& session) const override;
};

}  // namespace fr
