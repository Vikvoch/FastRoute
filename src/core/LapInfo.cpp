#include "core/LapInfo.h"

#if __has_include("core/routeproperties/RouteProperty.h")
#include "core/routeproperties/RouteProperty.h"
#define FR_LAPINFO_HAVE_ROUTEPROPERTY 1
#endif

namespace fr {

namespace {
#ifdef FR_LAPINFO_HAVE_ROUTEPROPERTY
// Adapts to the compareTo signature chosen by the route property port (RouteProperty.CompareTo(object)).
template <typename P>
int compareRouteProperties(const P& a, const P& b) {
    if constexpr (requires { a->compareTo(b); })
        return a->compareTo(b);
    else if constexpr (requires { a->compareTo(b.get()); })
        return a->compareTo(b.get());
    else
        return a->compareTo(*b);
}
#endif
}  // namespace

int LapInfo::compareProperty(const LapInfo& other, int propertyIndex) const {
    if (propertyIndex > static_cast<int>(properties_.size()) - 1 || propertyIndex > static_cast<int>(other.getProperties().size()) - 1)
        return 0;
#ifdef FR_LAPINFO_HAVE_ROUTEPROPERTY
    int result = compareRouteProperties((*this)[propertyIndex], other[propertyIndex]);
#else
    int result = 0;  // route properties not available in this build
#endif
    if (result == 0) {
        if (index() == -1)
            result = 1;
        else if (other.index() == -1)
            result = -1;
        else
            result = (index() > other.index()) - (index() < other.index());
    }
    return result;
}

}  // namespace fr
