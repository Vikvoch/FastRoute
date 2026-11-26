// Port of QuickRoute.BusinessEntities.AdjustedRouteSegment.
#pragma once

#include "core/AdjustedWaypoint.h"
#include "core/Fwd.h"

#include <vector>

namespace fr {

class AdjustedRouteSegment {
public:
    std::vector<AdjustedWaypointPtr>& waypoints() { return waypoints_; }
    const std::vector<AdjustedWaypointPtr>& waypoints() const { return waypoints_; }
    void setWaypoints(const std::vector<AdjustedWaypointPtr>& v) { waypoints_ = v; }

    AdjustedWaypointPtr firstWaypoint() const { return waypoints_.empty() ? nullptr : waypoints_.front(); }
    AdjustedWaypointPtr lastWaypoint() const { return waypoints_.empty() ? nullptr : waypoints_.back(); }

private:
    std::vector<AdjustedWaypointPtr> waypoints_;
};

}  // namespace fr
