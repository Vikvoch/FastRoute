// Port of QuickRoute.BusinessEntities.DashedAdjustedWaypointCreator (experimental).
#pragma once

#include "core/IAdjustedWaypointCreator.h"

namespace fr {

class DashedAdjustedWaypointCreator : public IAdjustedWaypointCreator {
public:
    static inline WaypointAttribute experimental_dashWaypointAttribute = WaypointAttribute::Distance;
    static inline double experimental_dashLength = 250.0;

    std::vector<AdjustedWaypointPtr> create(const AdjustedRoute& adjustedRoute, const ParameterizedLocation& startPL,
                                            const ParameterizedLocation& endPL, const Session& session) const override;
};

}  // namespace fr
