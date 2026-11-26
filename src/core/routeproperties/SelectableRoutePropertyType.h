// Port of QuickRoute.BusinessEntities.RouteProperties.SelectableRoutePropertyType(+Collection).
// The data type lives in core/ApplicationSettings.h (fr::SelectableRoutePropertyTypeName, the property type given
// by its C# class name); these are the C# members on top of it.
#pragma once

#include "core/ApplicationSettings.h"
#include "core/routeproperties/RoutePropertyTypes.h"

namespace fr::rp {

using SelectableRoutePropertyType = fr::SelectableRoutePropertyTypeName;
using SelectableRoutePropertyTypeCollection = fr::SelectableRoutePropertyTypeNameCollection;

// C# SelectableRoutePropertyType.ToString(): the localized property name.
inline QString toString(const SelectableRoutePropertyType& t) { return RoutePropertyTypes::displayName(t.routePropertyType); }

// C# SelectableRoutePropertyTypeCollection.ContainsRoutePropertyType(Type)
inline bool containsRoutePropertyType(const SelectableRoutePropertyTypeCollection& c, const QString& routePropertyType) {
    for (const auto& t : c)
        if (t.routePropertyType == routePropertyType) return true;
    return false;
}

// C# SelectableRoutePropertyTypeCollection.AddRange
inline void addRange(SelectableRoutePropertyTypeCollection& c, const SelectableRoutePropertyTypeCollection& items) {
    c.insert(c.end(), items.begin(), items.end());
}

}  // namespace fr::rp
