#include "core/WaypointAttributeString.h"

#include "core/Strings.h"

namespace fr {

WaypointAttributeString::WaypointAttributeString(std::optional<WaypointAttribute> waypointAttribute)
    : waypointAttribute_(waypointAttribute) {
    if (!waypointAttribute) {
        name_ = Strings::NoSecondaryColorCoding();
        unit_ = QStringLiteral("");
        return;
    }
    switch (*waypointAttribute) {
        case WaypointAttribute::Pace:
            name_ = Strings::Pace();
            unit_ = Strings::Unit_Pace();
            break;
        case WaypointAttribute::Speed:
            name_ = Strings::Speed();
            unit_ = Strings::Unit_Speed();
            break;
        case WaypointAttribute::HeartRate:
            name_ = Strings::HeartRate();
            unit_ = Strings::Unit_HeartRate();
            break;
        case WaypointAttribute::Altitude:
            name_ = Strings::Altitude();
            unit_ = Strings::Unit_Altitude();
            break;
        case WaypointAttribute::DirectionDeviationToNextLap:
            name_ = Strings::Direction();
            unit_ = Strings::Unit_Direction();
            break;
        case WaypointAttribute::MapReadingDuration:
            name_ = Strings::MapReadingDuration();
            unit_ = Strings::Unit_Time();
            break;
        default:
            name_ = QStringLiteral("");
            unit_ = QStringLiteral("");
            break;
    }
}

}  // namespace fr
