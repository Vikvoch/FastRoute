// Port of QuickRoute.BusinessEntities.IAdjustedWaypointCreator.
#pragma once

#include "core/Foundation.h"
#include "core/Fwd.h"

#include <vector>

namespace fr {

class IAdjustedWaypointCreator {
public:
    virtual ~IAdjustedWaypointCreator() = default;
    virtual std::vector<AdjustedWaypointPtr> create(const AdjustedRoute& adjustedRoute, const ParameterizedLocation& startPL,
                                                    const ParameterizedLocation& endPL, const Session& session) const = 0;
};

}  // namespace fr
