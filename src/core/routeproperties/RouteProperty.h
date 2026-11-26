// Port of QuickRoute.BusinessEntities.RouteProperties: RouteProperty (abstract base), RouteLocations,
// RouteMomentaneousProperty, RouteSpanProperty, RouteFromStartProperty, RetrieveExternalPropertyDelegate.
//
// FastRoute notes:
//  * C# RouteProperty.Value is 'object'. Here it is RoutePropertyValue, a std::variant
//    (std::monostate = C# null, double, int, bool, TimeSpan, DateTime, LongLat).
//  * C# System.Type identification (GetType(), typeof(X)) is replaced by typeName() = the C# class name
//    ("AverageRoutePace"); see RoutePropertyTypes (registry) for creating instances by name.
//  * C# IFormatProvider (ToString(provider)) is replaced by fr::rp::IFormatProvider (custom formatter).
//  * RouteLocations is a value type (the C# class overrides Equals/GetHashCode and is used by value).
//  * Instances must be owned by std::shared_ptr (AddToCache stores shared_from_this()).
#pragma once

#include "core/Foundation.h"
#include "core/Fwd.h"

#include <QString>

#include <functional>
#include <memory>
#include <variant>

namespace fr::rp {

class RouteProperty;
class RoutePropertyCacheManager;
using RoutePropertyPtr = std::shared_ptr<RouteProperty>;
using RoutePropertyCacheManagerPtr = std::shared_ptr<RoutePropertyCacheManager>;

// C# delegate double RetrieveExternalPropertyDelegate(string externalPropertyName); empty = null.
using RetrieveExternalPropertyDelegate = std::function<double(const QString&)>;

// The boxed C# value. std::monostate = null.
using RoutePropertyValue = std::variant<std::monostate, double, int, bool, TimeSpan, DateTime, LongLat>;

inline bool isNull(const RoutePropertyValue& v) { return std::holds_alternative<std::monostate>(v); }
// Convert.ToDouble semantics for double/int/bool (null -> 0); TimeSpan -> total seconds, DateTime -> ticks (FastRoute).
double toDouble(const RoutePropertyValue& v);
std::optional<double> toOptionalDouble(const RoutePropertyValue& v);
TimeSpan toTimeSpan(const RoutePropertyValue& v);            // zero if not a TimeSpan
std::optional<TimeSpan> toOptionalTimeSpan(const RoutePropertyValue& v);
DateTime toDateTime(const RoutePropertyValue& v);            // default if not a DateTime
int toInt(const RoutePropertyValue& v);                      // (int) cast; 0 if null

// C# IFormatProvider + ICustomFormatter: format(formatSpec, arg) is called for every "{0[:spec]}" item.
// spec is a null QString when the item has no format part.
class IFormatProvider {
public:
    virtual ~IFormatProvider() = default;
    virtual QString format(const QString& format, const RoutePropertyValue& arg) const = 0;
};

// string.Format(provider, compositeFormat, arg) for a single argument. provider == nullptr uses the current
// culture's default .NET formatting (supports "n<d>", "p<d>", custom numeric patterns and no-spec ToString()).
QString formatComposite(const IFormatProvider* provider, const QString& compositeFormat, const RoutePropertyValue& arg);
// arg.ToString(spec) with the current culture (spec may be null).
QString formatValueDefault(const QString& spec, const RoutePropertyValue& arg);

class RouteLocations {
public:
    RouteLocations(const OptPL& start, const OptPL& end) : start_(start), end_(end), location_(end) {}
    explicit RouteLocations(const OptPL& location) : start_(ParameterizedLocation::start()), end_(location), location_(location) {}

    const OptPL& start() const { return start_; }
    void setStart(const OptPL& v) { start_ = v; }
    const OptPL& end() const { return end_; }
    void setEnd(const OptPL& v) { end_ = v; }
    const OptPL& location() const { return location_; }
    void setLocation(const OptPL& v) { location_ = v; }
    bool isSpan() const { return start_.has_value() && end_.has_value(); }

    int compareTo(const RouteLocations& other) const;
    bool equals(const RouteLocations& o) const { return start_ == o.start_ && end_ == o.end_ && location_ == o.location_; }
    bool operator==(const RouteLocations& o) const { return equals(o); }
    // Strict weak ordering consistent with equals() (FastRoute: used as map key).
    bool operator<(const RouteLocations& o) const;

private:
    OptPL start_;
    OptPL end_;
    OptPL location_;
};

class RouteProperty : public std::enable_shared_from_this<RouteProperty> {
public:
    virtual ~RouteProperty() = default;

    // C# GetType().Name
    virtual QString typeName() const = 0;

    const RouteLocations& locations() const { return locations_; }
    const RoutePropertyCacheManagerPtr& cacheManager() const { return cacheManager_; }
    void setCacheManager(const RoutePropertyCacheManagerPtr& v) { cacheManager_ = v; }
    const RetrieveExternalPropertyDelegate& retrieveExternalProperty() const { return retrieveExternalProperty_; }

    // Lazily calculated.
    const RoutePropertyValue& value() const;
    virtual QString maxWidthString() const = 0;
    virtual bool containsValue() const = 0;

    RoutePropertyPtr getFromCache() const;
    void addToCache();

    // C# CompareTo(object). Returns -1 for null / different types (base implementation).
    virtual int compareTo(const RouteProperty* other) const;

    QString toString() const { return valueToString(value(), QString(), nullptr); }
    QString toString(const QString& format) const { return valueToString(value(), format, nullptr); }
    QString toString(const IFormatProvider* provider) const { return valueToString(value(), QString(), provider); }
    QString toString(const QString& format, const IFormatProvider* provider) const { return valueToString(value(), format, provider); }

protected:
    RouteProperty(const SessionPtr& session, const RouteLocations& locations, const RetrieveExternalPropertyDelegate& retrieveExternalProperty)
        : session_(session), locations_(locations), retrieveExternalProperty_(retrieveExternalProperty) {}

    const SessionPtr& session() const { return session_; }
    bool hasCache() const { return cacheManager_ != nullptr; }

    virtual void calculate() = 0;
    // format: null QString = C# null
    virtual QString valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const = 0;
    QString valueToString(const RoutePropertyValue& v) const { return valueToString(v, QString(), nullptr); }

    // Shared helpers for the comparison styles of the subclasses.
    static int compareTimeSpans(const RouteProperty* a, const RouteProperty* b);           // (TimeSpan)a.CompareTo((TimeSpan)b)
    static int compareNullableTimeSpansMax(const RouteProperty* a, const RouteProperty* b); // null -> TimeSpan.MaxValue
    static int compareNullableTimeSpansNullLast(const RouteProperty* a, const RouteProperty* b);
    static int compareDoubles(const RouteProperty* a, const RouteProperty* b);              // Convert.ToDouble(a).CompareTo(...)

    // Common "if cached: take value and return" prologue. Returns true if the value was taken from the cache.
    bool takeFromCache();

    mutable bool calculated_ = false;
    mutable RoutePropertyValue value_;

private:
    SessionPtr session_;
    RouteLocations locations_;
    RoutePropertyCacheManagerPtr cacheManager_;
    RetrieveExternalPropertyDelegate retrieveExternalProperty_;
};

class RouteMomentaneousProperty : public RouteProperty {
public:
    ParameterizedLocation location() const { return *locations().location(); }

protected:
    RouteMomentaneousProperty(const SessionPtr& session, const RouteLocations& locations, const RetrieveExternalPropertyDelegate& r)
        : RouteProperty(session, locations, r) {}
    RouteMomentaneousProperty(const SessionPtr& session, const ParameterizedLocation& location, const RetrieveExternalPropertyDelegate& r)
        : RouteProperty(session, RouteLocations(OptPL(location)), r) {}
};

class RouteSpanProperty : public RouteProperty {
public:
    ParameterizedLocation start() const { return *locations().start(); }
    ParameterizedLocation end() const { return *locations().end(); }
    // C# GetRouteFromStartPropertyType(): the C# class name of the corresponding "from start" property.
    virtual QString getRouteFromStartPropertyType() const = 0;

protected:
    RouteSpanProperty(const SessionPtr& session, const RouteLocations& locations, const RetrieveExternalPropertyDelegate& r)
        : RouteProperty(session, locations, r) {}
    RouteSpanProperty(const SessionPtr& session, const ParameterizedLocation& start, const ParameterizedLocation& end,
                      const RetrieveExternalPropertyDelegate& r)
        : RouteProperty(session, RouteLocations(OptPL(start), OptPL(end)), r) {}
};

class RouteFromStartProperty : public RouteProperty {
public:
    ParameterizedLocation location() const { return *locations().location(); }

protected:
    RouteFromStartProperty(const SessionPtr& session, const RouteLocations& locations, const RetrieveExternalPropertyDelegate& r)
        : RouteProperty(session, locations, r) {}
    RouteFromStartProperty(const SessionPtr& session, const ParameterizedLocation& location, const RetrieveExternalPropertyDelegate& r)
        : RouteProperty(session, RouteLocations(OptPL(location)), r) {}
};

}  // namespace fr::rp
