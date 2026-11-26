#include "core/Waypoint.h"

namespace fr {

Waypoint::Waypoint(const DateTime& time, const LongLat& longLat, std::optional<double> altitude, std::optional<double> heartRate,
                   std::optional<MapReadingState> mapReadingState)
    : altitude_(altitude), heartRate_(heartRate), longLat_(longLat), time_(time), mapReadingState_(mapReadingState) {}

WaypointPtr Waypoint::clone() const {
    auto waypoint = std::make_shared<Waypoint>(time_, longLat_, altitude_, heartRate_, mapReadingState_);
    for (const auto& [key, value] : attributes_) waypoint->attributes_[key] = value;
    return waypoint;
}

std::optional<double> Waypoint::getOriginalAttribute(WaypointAttribute attribute) const {
    if (attribute != WaypointAttribute::HeartRate && attribute != WaypointAttribute::Altitude)
        throw Exception(QStringLiteral(
            "The 'attribute' parameter must be either WaypointAttribute.HeartRate or WaypointAttribute.Altitude."));
    switch (attribute) {
        case WaypointAttribute::HeartRate: return heartRate_;
        case WaypointAttribute::Altitude: return altitude_;
        default: return std::nullopt;
    }
}

}  // namespace fr
