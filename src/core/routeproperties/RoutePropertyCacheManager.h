// Port of QuickRoute.BusinessEntities.RouteProperties.RoutePropertyCacheManager.
// Route property types are identified by their C# class name (RouteProperty::typeName()).
#pragma once

#include "core/routeproperties/RouteProperty.h"

#include <map>
#include <vector>

namespace fr::rp {

class RoutePropertyCacheManager {
public:
    void add(const RoutePropertyPtr& routeProperty);
    RoutePropertyPtr get(const QString& routePropertyType, const RouteLocations& locations) const;
    RoutePropertyPtr getClosest(const QString& routePropertyType, const RouteLocations& locations, ParameterizedLocation::Direction direction) const;
    RoutePropertyPtr getLastAdded(const QString& routePropertyType, const RouteLocations& desiredLocations) const;

private:
    static constexpr int itemsInLastAddedCache = 4;
    std::map<QString, std::map<RouteLocations, RoutePropertyPtr>> cache_;
    std::map<QString, std::vector<RoutePropertyPtr>> lastAddedCache_;
};

}  // namespace fr::rp
