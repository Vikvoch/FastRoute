// Port of QuickRoute.BusinessEntities.AdjustedWaypoint (a route waypoint in map image coordinates).
#pragma once

#include "core/Foundation.h"
#include "core/Fwd.h"

namespace fr {

class AdjustedWaypoint {
public:
    enum class AdjustedWaypointType : int { Normal = 0, Start, End, AlphaAdjustmentChange };

    AdjustedWaypoint() = default;
    AdjustedWaypoint(const PointD& location, const ParameterizedLocation& parameterizedLocation)
        : location_(location), parameterizedLocation_(parameterizedLocation) {}
    AdjustedWaypoint(const PointD& location, const ParameterizedLocation& parameterizedLocation, AdjustedWaypointType type)
        : location_(location), parameterizedLocation_(parameterizedLocation), type_(type) {}

    const PointD& location() const { return location_; }
    void setLocation(const PointD& v) { location_ = v; }
    const ParameterizedLocation& parameterizedLocation() const { return parameterizedLocation_; }
    void setParameterizedLocation(const ParameterizedLocation& v) { parameterizedLocation_ = v; }
    AdjustedWaypointType type() const { return type_; }
    void setType(AdjustedWaypointType v) { type_ = v; }

    int compareTo(const AdjustedWaypoint& other) const {
        const int result = parameterizedLocation_.compareTo(other.parameterizedLocation_);
        if (result == 0) {
            const int a = static_cast<int>(type_);
            const int b = static_cast<int>(other.type_);
            return (a > b) - (a < b);
        }
        return result;
    }

private:
    PointD location_;
    ParameterizedLocation parameterizedLocation_;
    AdjustedWaypointType type_ = AdjustedWaypointType::Normal;
};

}  // namespace fr
