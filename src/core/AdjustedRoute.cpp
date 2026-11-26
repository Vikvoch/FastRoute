#include "core/AdjustedRoute.h"

#include "core/LinearAlgebraUtil.h"

#include <algorithm>
#include <cmath>

namespace fr {

std::optional<RectangleD> AdjustedRoute::getBoundingRectangle(const OptPL& pl0, const OptPL& pl1) const {
    const std::optional<PointD> location0 = getLocationFromParameterizedLocation(pl0);
    const std::optional<PointD> location1 = getLocationFromParameterizedLocation(pl1);
    if (!location0 || !location1) return std::nullopt;
    double minX = std::min(location0->x, location1->x);
    double maxX = std::max(location0->x, location1->x);
    double minY = std::min(location0->y, location1->y);
    double maxY = std::max(location0->y, location1->y);
    ParameterizedLocation pl(pl0->segmentIndex(), std::ceil(pl0->value()));
    while (pl < *pl1) {
        pl = pl.nextNode();
        if (static_cast<int>(pl.value()) >= static_cast<int>(segments_[pl.segmentIndex()]->waypoints().size()))
            pl = ParameterizedLocation(pl.segmentIndex() + 1, 0.0);
        const PointD& location = segments_.at(static_cast<size_t>(pl.segmentIndex()))->waypoints().at(static_cast<size_t>(pl.value()))->location();
        if (location.x < minX) minX = location.x;
        if (location.x > maxX) maxX = location.x;
        if (location.y < minY) minY = location.y;
        if (location.y > maxY) maxY = location.y;
    }
    return RectangleD(minX, minY, maxX - minX, maxY - minY);
}

std::optional<PointD> AdjustedRoute::getLocationFromParameterizedLocation(const OptPL& pl) const {
    if (!pl) return std::nullopt;
    const auto& waypoints = segments_.at(static_cast<size_t>(pl->segmentIndex()))->waypoints();
    if (pl->value() <= waypoints[0]->parameterizedLocation().value()) return waypoints[0]->location();
    if (pl->value() >= waypoints.back()->parameterizedLocation().value()) return waypoints.back()->location();
    for (int i = static_cast<int>(pl->value()); i < static_cast<int>(waypoints.size()); i++) {
        if (pl->value() <= waypoints[i]->parameterizedLocation().value()) {
            const PointD& l0 = waypoints[i - 1]->location();
            const PointD& l1 = waypoints[i]->location();
            const double t = (pl->value() - waypoints[i - 1]->parameterizedLocation().value()) /
                             (waypoints[i]->parameterizedLocation().value() - waypoints[i - 1]->parameterizedLocation().value());
            return PointD(l0.x + t * (l1.x - l0.x), l0.y + t * (l1.y - l0.y));
        }
    }
    return waypoints.back()->location();
}

OptPL AdjustedRoute::getClosestParameterizedLocation(const std::optional<PointD>& location, double& distance) const {
    if (!location) {
        distance = 0.0;
        return std::nullopt;
    }
    double closestDistance = 0.0;
    ParameterizedLocation result(0, 0.0);
    bool found = false;
    const double nearbyLimit = 64.0;
    for (int i = 0; i < static_cast<int>(segments_.size()); i++) {
        const auto& waypoints = segments_[i]->waypoints();
        PointD previous = waypoints[0]->location();
        for (int j = 1; j < static_cast<int>(waypoints.size()); j++) {
            const PointD current = waypoints[j]->location();
            const bool longLine = LinearAlgebraUtil::distancePointToPoint(previous, current) > nearbyLimit;
            if (LinearAlgebraUtil::distancePointToPoint(*location, current) < nearbyLimit || longLine) {
                double lineParameter;
                const double d = LinearAlgebraUtil::closestDistancePointToLine(*location, previous, current, lineParameter);
                if (d < closestDistance || !found) {
                    closestDistance = d;
                    const double v0 = waypoints[j - 1]->parameterizedLocation().value();
                    const double v1 = waypoints[j]->parameterizedLocation().value();
                    result = ParameterizedLocation(i, v0 + lineParameter * (v1 - v0));
                    found = true;
                }
            }
            previous = current;
        }
    }
    distance = closestDistance;
    if (!found) return std::nullopt;
    return result;
}

bool AdjustedRoute::isStartOfSegment(const OptPL& pl) const {
    if (!pl) return false;
    return pl->value() == 0.0;
}

bool AdjustedRoute::isEndOfSegment(const OptPL& pl) const {
    if (!pl) return false;
    return pl->value() == static_cast<double>(segments_.at(static_cast<size_t>(pl->segmentIndex()))->waypoints().size()) - 1;
}

bool AdjustedRoute::isStartOfSegment(int /*segmentIndex*/, double waypointIndex) const { return waypointIndex == 0.0; }

bool AdjustedRoute::isEndOfSegment(int segmentIndex, double waypointIndex) const {
    return waypointIndex == static_cast<double>(segments_.at(static_cast<size_t>(segmentIndex))->waypoints().size()) - 1;
}

ParameterizedLocation AdjustedRoute::getFirstParameterizedLocation() const { return ParameterizedLocation(0, 0.0); }

ParameterizedLocation AdjustedRoute::getLastParameterizedLocation() const {
    return ParameterizedLocation(static_cast<int>(segments_.size()) - 1, lastSegment()->lastWaypoint()->parameterizedLocation().value());
}

double AdjustedRoute::getWaypointIndexFromParameterizedLocation(const OptPL& pl) const {
    if (!pl) return 0.0;
    const auto& waypoints = segments_.at(static_cast<size_t>(pl->segmentIndex()))->waypoints();
    if (pl->value() <= waypoints[0]->parameterizedLocation().value()) return 0.0;
    if (pl->value() >= waypoints.back()->parameterizedLocation().value()) return static_cast<double>(waypoints.size()) - 1;
    for (int i = 1; i < static_cast<int>(waypoints.size()); i++) {
        if (pl->value() <= waypoints[i]->parameterizedLocation().value()) {
            const double t = (pl->value() - waypoints[i - 1]->parameterizedLocation().value()) /
                             (waypoints[i]->parameterizedLocation().value() - waypoints[i - 1]->parameterizedLocation().value());
            return static_cast<double>(i - 1) + t;
        }
    }
    return static_cast<double>(waypoints.size()) - 1;
}

std::optional<PointD> AdjustedRoute::getDirectionVectorFromParameterizedLocation(const OptPL& pl) const {
    if (!pl) return std::nullopt;
    const double waypointIndex = getWaypointIndexFromParameterizedLocation(pl);
    const auto& waypoints = segments_.at(static_cast<size_t>(pl->segmentIndex()))->waypoints();
    if (waypointIndex == std::floor(waypointIndex)) {
        if (waypointIndex == 0.0) return LinearAlgebraUtil::normalize(waypoints.at(1)->location() - waypoints.at(0)->location());
        const int index = static_cast<int>(waypointIndex);
        const int lastIndex = static_cast<int>(waypoints.size()) - 1;
        if (index == lastIndex) return LinearAlgebraUtil::normalize(waypoints[lastIndex]->location() - waypoints[lastIndex - 1]->location());
        const PointD& previous = waypoints[index - 1]->location();
        const PointD& current = waypoints[index]->location();
        const PointD& next = waypoints[index + 1]->location();
        return LinearAlgebraUtil::normalize(LinearAlgebraUtil::normalize(next - current) + LinearAlgebraUtil::normalize(current - previous));
    }
    const AdjustedWaypoint& w0 = *waypoints[static_cast<size_t>(std::floor(waypointIndex))];
    const AdjustedWaypoint& w1 = *waypoints[static_cast<size_t>(std::ceil(waypointIndex))];
    return LinearAlgebraUtil::normalize(w1.location() - w0.location());
}

PointD AdjustedRoute::getLocationFromWaypointIndex(int segmentIndex, double waypointIndex) const {
    const auto& waypoints = segments_.at(static_cast<size_t>(segmentIndex))->waypoints();
    if (waypointIndex <= 0.0) return waypoints[0]->location();
    if (waypointIndex >= static_cast<double>(waypoints.size()) - 1) return waypoints.back()->location();
    const int index = static_cast<int>(std::floor(waypointIndex));
    const PointD& l0 = waypoints[index]->location();
    const PointD& l1 = waypoints[index + 1]->location();
    const double t = waypointIndex - std::floor(waypointIndex);
    return l0 + t * (l1 - l0);
}

AdjustedWaypointPtr AdjustedRoute::createWaypointFromParameterizedLocation(const ParameterizedLocation& pl,
                                                                         AdjustedWaypoint::AdjustedWaypointType type) const {
    return std::make_shared<AdjustedWaypoint>(getLocationFromParameterizedLocation(pl).value(), pl, type);
}

std::vector<AdjustedWaypointPtr> AdjustedRoute::getAllWaypoints() const {
    std::vector<AdjustedWaypointPtr> list;
    for (const auto& segment : segments_) list.insert(list.end(), segment->waypoints().begin(), segment->waypoints().end());
    return list;
}

}  // namespace fr
