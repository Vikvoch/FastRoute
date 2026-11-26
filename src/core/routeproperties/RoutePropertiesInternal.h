// Internal helpers shared by the route property implementations (not part of the public API).
#pragma once

#include "core/AdjustedRoute.h"
#include "core/ConvertUtil.h"
#include "core/LapCollection.h"
#include "core/LinearAlgebraUtil.h"
#include "core/Route.h"
#include "core/RouteSegment.h"
#include "core/Session.h"
#include "core/Strings.h"
#include "core/Waypoint.h"
#include "core/numeric/TimeConverter.h"
#include "core/routeproperties/RouteProperties.h"

namespace fr::rp::detail {

using Dir = ParameterizedLocation::Direction;

inline RoutePropertyValue fromOpt(const std::optional<double>& d) {
    if (d) return *d;
    return std::monostate{};
}

inline RoutePropertyValue fromOpt(const std::optional<TimeSpan>& t) {
    if (t) return *t;
    return std::monostate{};
}

// pl.IsNode ? segments[si].Waypoints[(int)v] : CreateWaypointFromParameterizedLocation(pl)
inline WaypointPtr waypointAt(const Route& route, const ParameterizedLocation& pl) {
    if (pl.isNode()) return route.segments()[static_cast<size_t>(pl.segmentIndex())]->waypoints()[static_cast<size_t>(pl.value())];
    return route.createWaypointFromParameterizedLocation(pl);
}

inline int waypointCount(const Route& route, int segmentIndex) {
    return static_cast<int>(route.segments()[static_cast<size_t>(segmentIndex)]->waypoints().size());
}

inline QString elapsedTimeString(const TimeSpan& t, int noOfDecimals = -1) {
    numeric::TimeConverter tc(numeric::TimeConverter::TimeConverterType::ElapsedTime);
    if (noOfDecimals >= 0) tc.setNoOfDecimals(noOfDecimals);
    return tc.toString(t);
}

// The common ValueToString of the TimeSpan properties.
inline QString timeSpanToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) {
    if (!provider) return elapsedTimeString(toTimeSpan(v));
    return formatComposite(provider, format.isNull() ? QStringLiteral("{0}") : format, toTimeSpan(v));
}

// The common ValueToString of the double? properties ("-" for null).
inline QString nullableDoubleToString(const RoutePropertyValue& v, QString format, const IFormatProvider* provider, const char* defaultFormat) {
    if (format.isNull()) format = QString::fromLatin1(defaultFormat);
    if (isNull(v)) return QStringLiteral("-");
    return formatComposite(provider, format, toDouble(v));
}

// Same with "+" prefix for positive values when no provider is given.
inline QString signedNullableDoubleToString(const RoutePropertyValue& v, QString format, const IFormatProvider* provider, const char* defaultFormat) {
    if (format.isNull()) format = QString::fromLatin1(defaultFormat);
    const bool hasValue = !isNull(v);
    QString text = hasValue ? formatComposite(provider, format, toDouble(v)) : QStringLiteral("-");
    if (hasValue && !provider) text = (toDouble(v) > 0.0 ? QStringLiteral("+") : QString()) + text;
    return text;
}

inline QString doubleToString(const RoutePropertyValue& v, QString format, const IFormatProvider* provider, const char* defaultFormat) {
    if (format.isNull()) format = QString::fromLatin1(defaultFormat);
    return formatComposite(provider, format, toDouble(v));
}

inline QString nullableTimeSpanToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) {
    if (isNull(v)) return QStringLiteral("-");
    return timeSpanToString(v, format, provider);
}

// TimeSpan.Zero -> "-", otherwise elapsed time with one decimal (no provider).
inline QString zeroDashTimeSpanToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) {
    if (toTimeSpan(v) == TimeSpan::zero()) return QStringLiteral("-");
    if (!provider) return elapsedTimeString(toTimeSpan(v), 1);
    return formatComposite(provider, format.isNull() ? QStringLiteral("{0}") : format, toTimeSpan(v));
}

// Value of an inner property (optionally sharing the cache manager).
template <typename T, typename... Args>
RoutePropertyValue innerValue(const RoutePropertyCacheManagerPtr& cacheManager, Args&&... args) {
    auto p = std::make_shared<T>(std::forward<Args>(args)...);
    if (cacheManager) p->setCacheManager(cacheManager);
    return p->value();
}

}  // namespace fr::rp::detail
