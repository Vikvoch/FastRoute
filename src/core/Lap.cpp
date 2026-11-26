#include "core/Lap.h"

#include "core/Route.h"

namespace fr {

LongLat Lap::getLocation(const Route& route) const {
    const OptPL pl = route.getParameterizedLocationFromTime(time_);
    return route.getLocationFromParameterizedLocation(pl.value());
}

int Lap::compareTo(const Lap& other) const {
    const int64_t difference = time_.ticks() - other.time().ticks();
    const int sign = (difference > 0) - (difference < 0);
    if (sign != 0) return sign;
    const int a = static_cast<int>(lapType_);
    const int b = static_cast<int>(other.lapType_);
    return -((a > b) - (a < b));
}

}  // namespace fr
