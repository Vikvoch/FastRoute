// "From start" route properties (value of the corresponding span property from the route start to a location).
#include "core/LapType.h"
#include "core/routeproperties/RoutePropertiesInternal.h"
#include "core/routeproperties/RoutePropertyCacheManager.h"

namespace fr::rp {

using namespace detail;

namespace {
bool containsAttr(const SessionPtr& s, WaypointAttribute a) { return s->route()->containsWaypointAttribute(a); }
int compareInts(const RouteProperty* a, const RouteProperty* b) {
    const int x = toInt(a->value()), y = toInt(b->value());
    return x < y ? -1 : (x > y ? 1 : 0);
}
}  // namespace

// Name, Span: classes; PASS_CACHE: whether the inner span property gets this property's cache manager;
// MAXW: max width value; CONTAINS: containsValue() expression; TOSTRING: valueToString body expression.
#define FR_RP_FS(Name, Span, PASS_CACHE, MAXW, CONTAINS, TOSTRING)                                                  \
    QString Name::maxWidthString() const { return valueToString(MAXW); }                                            \
    bool Name::containsValue() const { return CONTAINS; }                                                           \
    void Name::calculate() {                                                                                         \
        if (takeFromCache()) return;                                                                                 \
        value_ = innerValue<Span>(PASS_CACHE ? cacheManager() : RoutePropertyCacheManagerPtr(), session(), ParameterizedLocation::start(), location(), \
                                  retrieveExternalProperty());                                                       \
        addToCache();                                                                                                \
    }                                                                                                                \
    QString Name::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const { \
        (void)format;                                                                                                \
        (void)provider;                                                                                              \
        return TOSTRING;                                                                                             \
    }

#define ALT containsAttr(session(), WaypointAttribute::Altitude)
#define HR containsAttr(session(), WaypointAttribute::HeartRate)
#define MRD containsAttr(session(), WaypointAttribute::MapReadingDuration)

FR_RP_FS(AltitudeDifferenceFromStart, AltitudeDifference, true, 9999.0, ALT, signedNullableDoubleToString(v, format, provider, "{0:n0}"))
FR_RP_FS(AscentFromStart, Ascent, true, 9999.0, ALT, nullableDoubleToString(v, format, provider, "{0:n0}"))
FR_RP_FS(DescentFromStart, Descent, true, 9999.0, ALT, nullableDoubleToString(v, format, provider, "{0:n0}"))
FR_RP_FS(AverageDirectionDeviationToNextLapFromStart, AverageDirectionDeviationToNextLap, true, 999.0, true,
         doubleToString(v, format, provider, "{0:n0}"))
FR_RP_FS(AverageHeartRateFromStart, AverageHeartRate, true, 999.0, HR, nullableDoubleToString(v, format, provider, "{0:n0}"))
FR_RP_FS(MaxHeartRateFromStart, MaxHeartRate, true, 999.0, HR, nullableDoubleToString(v, format, provider, "{0:n0}"))
FR_RP_FS(MinHeartRateFromStart, MinHeartRate, true, 999.0, HR, nullableDoubleToString(v, format, provider, "{0:n0}"))
FR_RP_FS(AverageInclinationFromStart, AverageInclination, true, 99.9, ALT, signedNullableDoubleToString(v, format, provider, "{0:n1}"))
FR_RP_FS(AverageRoutePaceFromStart, AverageRoutePace, true, TimeSpan(999, 59, 59), true, timeSpanToString(v, format, provider))
FR_RP_FS(AverageStraightLinePaceFromStart, AverageStraightLinePace, true, TimeSpan(999, 59, 59), true, timeSpanToString(v, format, provider))
FR_RP_FS(AverageRouteSpeedFromStart, AverageRouteSpeed, true, 999.9, true, doubleToString(v, format, provider, "{0:n1}"))
FR_RP_FS(AverageStraightLineSpeedFromStart, AverageStraightLineSpeed, true, 999.9, true, doubleToString(v, format, provider, "{0:n1}"))
FR_RP_FS(ElapsedTimeFromStart, ElapsedTime, true, TimeSpan(29, 59, 59), true, timeSpanToString(v, format, provider))
FR_RP_FS(RouteDistanceFromStart, RouteDistance, true, 99999, true, doubleToString(v, format, provider, "{0:n0}"))
FR_RP_FS(StraightLineDistanceFromStart, StraightLineDistance, true, 99999, true, doubleToString(v, format, provider, "{0:n0}"))

FR_RP_FS(AverageMapReadingTimeFromStart, AverageMapReadingTime, false, TimeSpan(0, 9, 59), MRD, zeroDashTimeSpanToString(v, format, provider))
FR_RP_FS(AverageTimeBetweenMapReadingsFromStart, AverageTimeBetweenMapReadings, false, TimeSpan(0, 9, 59), MRD,
         zeroDashTimeSpanToString(v, format, provider))
FR_RP_FS(AveragePaceWhenNotReadingMapFromStart, AveragePaceWhenNotReadingMap, false, TimeSpan(999, 59, 59), MRD,
         nullableTimeSpanToString(v, format, provider))
FR_RP_FS(AveragePaceWhenReadingMapFromStart, AveragePaceWhenReadingMap, false, TimeSpan(999, 59, 59), MRD,
         nullableTimeSpanToString(v, format, provider))
FR_RP_FS(CircleTimeInSpanFromStart, CircleTimeInSpan, false, TimeSpan(29, 59, 59), true, timeSpanToString(v, format, provider))
FR_RP_FS(MapReadingDurationFromStart, MapReadingDurationInSpan, false, TimeSpan(0, 9, 59), MRD,
         containsValue() ? timeSpanToString(v, format, provider) : QStringLiteral("-"))
FR_RP_FS(MapReadingPercentageFromStart, MapReadingPercentage, false, 1, MRD,
         containsValue() ? formatComposite(provider, format.isNull() ? QStringLiteral("{0:p1}") : format, toDouble(v)) : QStringLiteral("-"))
FR_RP_FS(NumberOfMapReadingsFromStart, NumberOfMapReadings, false, 9999, MRD,
         containsValue() ? formatComposite(provider, format.isNull() ? QStringLiteral("{0}") : format, v) : QStringLiteral("-"))

// FastRoute: several of the original CompareTo methods cast to the wrong type (InvalidCastException); the
// comparisons below compare the actual value types.
int AverageMapReadingTimeFromStart::compareTo(const RouteProperty* other) const { return compareTimeSpans(this, other); }
int AverageTimeBetweenMapReadingsFromStart::compareTo(const RouteProperty* other) const { return compareTimeSpans(this, other); }
int AveragePaceWhenNotReadingMapFromStart::compareTo(const RouteProperty* other) const { return compareNullableTimeSpansMax(this, other); }
int AveragePaceWhenReadingMapFromStart::compareTo(const RouteProperty* other) const { return compareNullableTimeSpansMax(this, other); }
int AverageRoutePaceFromStart::compareTo(const RouteProperty* other) const { return compareTimeSpans(this, other); }
int AverageStraightLinePaceFromStart::compareTo(const RouteProperty* other) const { return compareTimeSpans(this, other); }
int CircleTimeInSpanFromStart::compareTo(const RouteProperty* other) const { return compareTimeSpans(this, other); }
int ElapsedTimeFromStart::compareTo(const RouteProperty* other) const { return compareTimeSpans(this, other); }
int MapReadingDurationFromStart::compareTo(const RouteProperty* other) const { return compareTimeSpans(this, other); }
int MapReadingPercentageFromStart::compareTo(const RouteProperty* other) const { return compareDoubles(this, other); }
int NumberOfMapReadingsFromStart::compareTo(const RouteProperty* other) const { return compareInts(this, other); }

// ---------------------------------------------------------------- CircleTimeAt(Start|End)OfSpanFromStart
namespace {
template <typename SpanT>
TimeSpan sumCircleTimesOverLaps(const SessionPtr& session, const ParameterizedLocation& location, const RetrieveExternalPropertyDelegate& r) {
    const Route& route = *session->route();
    const DateTime t = route.getTimeFromParameterizedLocation(location);
    const LapCollection& laps = *session->laps();
    TimeSpan sum;
    for (int i = 1; i < laps.count(); i++) {
        if (laps[i]->lapType() != LapType::Start && t >= laps[i]->time()) {
            const OptPL s = route.getParameterizedLocationFromTime(laps[i - 1]->time());
            const OptPL e = route.getParameterizedLocationFromTime(laps[i]->time());
            if (!s || !e) continue;  // FastRoute: null guard
            sum += toTimeSpan(innerValue<SpanT>(nullptr, session, *s, *e, r));
        }
    }
    return sum;
}
}  // namespace

QString CircleTimeAtEndOfSpanFromStart::maxWidthString() const { return valueToString(TimeSpan(29, 59, 59)); }
bool CircleTimeAtEndOfSpanFromStart::containsValue() const { return true; }
void CircleTimeAtEndOfSpanFromStart::calculate() {
    if (takeFromCache()) return;
    value_ = sumCircleTimesOverLaps<CircleTimeAtEndOfSpan>(session(), location(), retrieveExternalProperty());
    addToCache();
}
int CircleTimeAtEndOfSpanFromStart::compareTo(const RouteProperty* other) const { return compareTimeSpans(this, other); }
QString CircleTimeAtEndOfSpanFromStart::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return timeSpanToString(v, format, provider);
}

QString CircleTimeAtStartOfSpanFromStart::maxWidthString() const { return valueToString(TimeSpan(29, 59, 59)); }
bool CircleTimeAtStartOfSpanFromStart::containsValue() const { return true; }
void CircleTimeAtStartOfSpanFromStart::calculate() {
    if (takeFromCache()) return;
    value_ = sumCircleTimesOverLaps<CircleTimeAtStartOfSpan>(session(), location(), retrieveExternalProperty());
    addToCache();
}
int CircleTimeAtStartOfSpanFromStart::compareTo(const RouteProperty* other) const { return compareTimeSpans(this, other); }
QString CircleTimeAtStartOfSpanFromStart::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return timeSpanToString(v, format, provider);
}

// ---------------------------------------------------------------- RouteToStraightLineFromStart
QString RouteToStraightLineFromStart::maxWidthString() const { return valueToString(9.999); }
bool RouteToStraightLineFromStart::containsValue() const { return true; }
void RouteToStraightLineFromStart::calculate() {
    if (takeFromCache()) return;
    const double num = toDouble(innerValue<RouteDistanceFromStart>(nullptr, session(), location(), retrieveExternalProperty()));
    const double num2 = toDouble(innerValue<StraightLineDistanceFromStart>(nullptr, session(), location(), retrieveExternalProperty()));
    value_ = num2 != 0.0 ? (num - num2) / num2 : 0.0;
    addToCache();
}
QString RouteToStraightLineFromStart::valueToString(const RoutePropertyValue& v, const QString&, const IFormatProvider*) const {
    return formatValueDefault(QStringLiteral("p1"), toDouble(v));
}

}  // namespace fr::rp
