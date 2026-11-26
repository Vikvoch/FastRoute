#include "core/DashedAdjustedWaypointCreator.h"

#include "core/AdjustedRoute.h"
#include "core/Route.h"
#include "core/Session.h"

namespace fr {

std::vector<AdjustedWaypointPtr> DashedAdjustedWaypointCreator::create(const AdjustedRoute& adjustedRoute, const ParameterizedLocation& startPL,
                                                                       const ParameterizedLocation& endPL, const Session& session) const {
    std::vector<AdjustedWaypointPtr> list;
    for (int i = startPL.segmentIndex(); i <= endPL.segmentIndex(); i++) {
        const AdjustedRouteSegment& segment = *adjustedRoute.segments().at(static_cast<size_t>(i));
        ParameterizedLocation previousPL = segment.firstWaypoint()->parameterizedLocation();
        const double previousValue =
            session.route()->getAttributeFromParameterizedLocation(experimental_dashWaypointAttribute, previousPL).value_or(0.0);
        double previousDash = previousValue / experimental_dashLength;
        for (const auto& waypoint : segment.waypoints()) {
            if (!(waypoint->parameterizedLocation() >= startPL) || !(waypoint->parameterizedLocation() <= endPL)) continue;
            const double value =
                session.route()->getAttributeFromParameterizedLocation(experimental_dashWaypointAttribute, waypoint->parameterizedLocation()).value_or(0.0);
            const double dash = value / experimental_dashLength;
            if (static_cast<int>(dash) > static_cast<int>(previousDash)) {
                for (int k = static_cast<int>(previousDash) + 1; static_cast<double>(k) < dash; k++) {
                    const double t = (static_cast<double>(k) - previousDash) / (dash - previousDash);
                    const ParameterizedLocation pl(i, (1.0 - t) * previousPL.value() + t * waypoint->parameterizedLocation().value());
                    list.push_back(adjustedRoute.createWaypointFromParameterizedLocation(pl, AdjustedWaypoint::AdjustedWaypointType::Normal));
                }
                previousPL = waypoint->parameterizedLocation();
                previousDash = dash;
            }
            list.push_back(waypoint);
        }
    }
    return list;
}

}  // namespace fr
