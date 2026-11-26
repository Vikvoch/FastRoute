// Port of QuickRoute.BusinessEntities.Waypoint.
#pragma once

#include "core/Foundation.h"
#include "core/Fwd.h"

#include <map>
#include <optional>

namespace fr {

class Waypoint {
public:
    using AttributeMap = std::map<WaypointAttribute, std::optional<double>>;

    Waypoint() = default;
    Waypoint(const DateTime& time, const LongLat& longLat, std::optional<double> altitude, std::optional<double> heartRate,
             std::optional<MapReadingState> mapReadingState);

    const DateTime& time() const { return time_; }
    void setTime(const DateTime& v) { time_ = v; }
    const LongLat& longLat() const { return longLat_; }
    void setLongLat(const LongLat& v) { longLat_ = v; }
    std::optional<double> altitude() const { return altitude_; }
    void setAltitude(std::optional<double> v) { altitude_ = v; }
    std::optional<double> heartRate() const { return heartRate_; }
    void setHeartRate(std::optional<double> v) { heartRate_ = v; }
    std::optional<MapReadingState> mapReadingState() const { return mapReadingState_; }
    void setMapReadingState(std::optional<MapReadingState> v) { mapReadingState_ = v; }

    // Non-serialized cache of calculated attributes (filled by Route::calculateWaypointAttributes).
    // Like the C# Dictionary indexer, reading a missing key through attributes().at() throws.
    AttributeMap& attributes() { return attributes_; }
    const AttributeMap& attributes() const { return attributes_; }

    WaypointPtr clone() const;

    // Only WaypointAttribute::HeartRate and WaypointAttribute::Altitude are allowed.
    std::optional<double> getOriginalAttribute(WaypointAttribute attribute) const;

private:
    std::optional<double> altitude_;
    std::optional<double> heartRate_;
    LongLat longLat_;
    DateTime time_;
    std::optional<MapReadingState> mapReadingState_;
    AttributeMap attributes_;
};

}  // namespace fr
