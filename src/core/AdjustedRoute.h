// Port of QuickRoute.BusinessEntities.AdjustedRoute (the route in map image coordinates).
#pragma once

#include "core/AdjustedRouteSegment.h"
#include "core/AdjustedWaypoint.h"
#include "core/Foundation.h"
#include "core/Fwd.h"

#include <optional>
#include <vector>

namespace fr {

class AdjustedRoute {
public:
    std::vector<AdjustedRouteSegmentPtr>& segments() { return segments_; }
    const std::vector<AdjustedRouteSegmentPtr>& segments() const { return segments_; }
    void setSegments(const std::vector<AdjustedRouteSegmentPtr>& v) { segments_ = v; }

    AdjustedRouteSegmentPtr firstSegment() const { return segments_.empty() ? nullptr : segments_.front(); }
    AdjustedRouteSegmentPtr lastSegment() const { return segments_.empty() ? nullptr : segments_.back(); }

    // nullopt arguments/results correspond to C# null.
    std::optional<RectangleD> getBoundingRectangle(const OptPL& pl0, const OptPL& pl1) const;
    std::optional<PointD> getLocationFromParameterizedLocation(const OptPL& parameterizedLocation) const;
    OptPL getClosestParameterizedLocation(const std::optional<PointD>& location, double& distance) const;
    bool isStartOfSegment(const OptPL& pl) const;
    bool isEndOfSegment(const OptPL& pl) const;
    bool isStartOfSegment(int segmentIndex, double waypointIndex) const;
    bool isEndOfSegment(int segmentIndex, double waypointIndex) const;
    ParameterizedLocation getFirstParameterizedLocation() const;
    ParameterizedLocation getLastParameterizedLocation() const;
    double getWaypointIndexFromParameterizedLocation(const OptPL& pl) const;
    std::optional<PointD> getDirectionVectorFromParameterizedLocation(const OptPL& pl) const;
    PointD getLocationFromWaypointIndex(int segmentIndex, double waypointIndex) const;
    AdjustedWaypointPtr createWaypointFromParameterizedLocation(const ParameterizedLocation& pl, AdjustedWaypoint::AdjustedWaypointType type) const;
    std::vector<AdjustedWaypointPtr> getAllWaypoints() const;

private:
    std::vector<AdjustedRouteSegmentPtr> segments_;
};

}  // namespace fr
