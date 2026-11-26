// Port of QuickRoute.BusinessEntities.RouteSegment.
#pragma once

#include "core/Fwd.h"
#include "core/Waypoint.h"

#include <vector>

namespace fr {

class RouteSegment {
public:
    std::vector<WaypointPtr>& waypoints() { return waypoints_; }
    const std::vector<WaypointPtr>& waypoints() const { return waypoints_; }
    void setWaypoints(const std::vector<WaypointPtr>& v) { waypoints_ = v; }

    WaypointPtr firstWaypoint() const { return waypoints_.empty() ? nullptr : waypoints_.front(); }
    WaypointPtr lastWaypoint() const { return waypoints_.empty() ? nullptr : waypoints_.back(); }

private:
    std::vector<WaypointPtr> waypoints_;
};

}  // namespace fr
