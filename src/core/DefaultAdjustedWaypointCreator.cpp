#include "core/DefaultAdjustedWaypointCreator.h"

#include "core/AdjustedRoute.h"

namespace fr {

std::vector<AdjustedWaypointPtr> DefaultAdjustedWaypointCreator::create(const AdjustedRoute& adjustedRoute, const ParameterizedLocation& startPL,
                                                                        const ParameterizedLocation& endPL, const Session& /*session*/) const {
    std::vector<AdjustedWaypointPtr> list;
    for (int i = startPL.segmentIndex(); i <= endPL.segmentIndex(); i++) {
        const AdjustedRouteSegment& segment = *adjustedRoute.segments().at(static_cast<size_t>(i));
        for (const auto& waypoint : segment.waypoints())
            if (waypoint->parameterizedLocation() >= startPL && waypoint->parameterizedLocation() <= endPL) list.push_back(waypoint);
    }
    return list;
}

}  // namespace fr
