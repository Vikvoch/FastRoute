// FastRoute replacement for the C# System.Type handling of route property types (typeof(X),
// Activator.CreateInstance(type, session, locations, retrieveExternalProperty), type.Name).
//
// Every concrete route property class is registered by its C# class name (e.g. "AverageRoutePace"), which is
// also the persisted identifier in ApplicationSettings (SelectableRoutePropertyTypeName::routePropertyType).
#pragma once

#include "core/RoutePropertyType.h"
#include "core/routeproperties/RouteProperty.h"

#include <QString>

#include <functional>
#include <vector>

namespace fr::rp {

enum class RoutePropertyKind { Momentaneous, Span, FromStart, Blank };

struct RoutePropertyTypeInfo {
    using Factory = std::function<RoutePropertyPtr(const SessionPtr&, const RouteLocations&, const RetrieveExternalPropertyDelegate&)>;

    QString name;                       // C# class name (Type.Name)
    RoutePropertyKind kind = RoutePropertyKind::Momentaneous;
    QString (*displayNameFn)() = nullptr;        // Strings::RoutePropertyName_<name>, may be null
    QString (*nameAndValueFormatFn)() = nullptr; // Strings::RoutePropertyNameAndValue_<name> ("...: {0}"), may be null
    QString routeFromStartPropertyType;          // span properties: GetRouteFromStartPropertyType().Name
    Factory create;

    // Strings.ResourceManager.GetString("RoutePropertyName_" + Name) ?? Name
    QString displayName() const { return displayNameFn ? displayNameFn() : name; }
    // Strings.ResourceManager.GetString("RoutePropertyNameAndValue_" + Name); null QString if missing
    QString nameAndValueFormat() const { return nameAndValueFormatFn ? nameAndValueFormatFn() : QString(); }
};

class RoutePropertyTypes {
public:
    RoutePropertyTypes() = delete;
    static const std::vector<RoutePropertyTypeInfo>& all();
    // nullptr if unknown
    static const RoutePropertyTypeInfo* find(const QString& name);
    static bool exists(const QString& name) { return find(name) != nullptr; }
    // Activator.CreateInstance(type, session, locations, retrieveExternalProperty); nullptr for unknown names.
    static RoutePropertyPtr create(const QString& name, const SessionPtr& session, const RouteLocations& locations,
                                   const RetrieveExternalPropertyDelegate& retrieveExternalProperty);
    // Display name (RoutePropertyName_* resource or the class name).
    static QString displayName(const QString& name);
    static bool isSpan(const QString& name);
    static bool isFromStart(const QString& name);
    static bool isMomentaneous(const QString& name);
};

// C# new RoutePropertyType(RouteProperty rp): the property's type name plus Location (momentaneous) or
// Start/End (span).
RoutePropertyType makeRoutePropertyType(const RouteProperty& p);

}  // namespace fr::rp
