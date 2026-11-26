// Momentaneous route properties (value at a single location).
#include "core/LongLatFormatter.h"
#include "core/routeproperties/RoutePropertiesInternal.h"
#include "core/routeproperties/RoutePropertyCacheManager.h"

#include <map>

namespace fr::rp {

using namespace detail;

namespace {
bool containsAttr(const SessionPtr& s, WaypointAttribute a) { return s->route()->containsWaypointAttribute(a); }

// LongLat.ToString(LongLatFormatter) (not part of the core LongLat port)
QString longLatToString(const LongLat& ll, const LongLatFormatter& formatter) {
    const double num = std::abs(ll.longitude());
    const double num2 = std::abs(ll.latitude());
    const QString secFmt = QStringLiteral("00") + (formatter.secondDecimalPlaces() > 0 ? "." + QString(formatter.secondDecimalPlaces(), '0') : QString());
    auto part = [&](double a, const QString& hemi) {
        return QString::number(std::floor(a), 'f', 0) + "° " + formatNumber(std::floor(60.0 * (a - std::floor(a))), "00") + "' " +
               (formatter.secondsVisible() ? formatNumber(std::floor(std::fmod(3600.0 * (a - std::floor(a)), 60.0)), secFmt) + "\" " : QString()) +
               hemi;
    };
    return part(num2, ll.latitude() < 0.0 ? formatter.s() : formatter.n()) + "   " +
           part(num, ll.longitude() < 0.0 ? formatter.w() : formatter.e());
}

QString yesNoMaxWidth() { return Strings::No().length() <= Strings::Yes().length() ? Strings::Yes() : Strings::No(); }
}  // namespace

// ---------------------------------------------------------------- Altitude
QString Altitude::maxWidthString() const { return valueToString(9999.0); }
bool Altitude::containsValue() const { return containsAttr(session(), WaypointAttribute::Altitude); }
void Altitude::calculate() {
    if (takeFromCache()) return;
    value_ = fromOpt(session()->route()->getAttributeFromParameterizedLocation(WaypointAttribute::Altitude, location()));
    addToCache();
}
QString Altitude::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return nullableDoubleToString(v, format, provider, "{0:n0}");
}

// ---------------------------------------------------------------- CircleTime*
#define FR_RP_DISTANCE_THRESHOLD(Name)                                                                                 \
    double Name::distanceThreshold() const {                                                                           \
        if (!distanceThreshold_ && retrieveExternalProperty()) distanceThreshold_ = retrieveExternalProperty()("CircleTimeRadius"); \
        return distanceThreshold_.value_or(0.0);                                                                       \
    }
FR_RP_DISTANCE_THRESHOLD(CircleTime)
FR_RP_DISTANCE_THRESHOLD(CircleTimeBackward)
FR_RP_DISTANCE_THRESHOLD(CircleTimeForward)
FR_RP_DISTANCE_THRESHOLD(CircleTimeAtEndOfSpan)
FR_RP_DISTANCE_THRESHOLD(CircleTimeAtStartOfSpan)
FR_RP_DISTANCE_THRESHOLD(CircleTimeInSpan)
FR_RP_DISTANCE_THRESHOLD(CircleTimeAtEndOfSpanFromStart)
FR_RP_DISTANCE_THRESHOLD(CircleTimeAtStartOfSpanFromStart)
FR_RP_DISTANCE_THRESHOLD(CircleTimeInSpanFromStart)

QString CircleTime::maxWidthString() const { return valueToString(TimeSpan(23, 59, 59)); }
bool CircleTime::containsValue() const { return true; }
void CircleTime::calculate() {
    if (takeFromCache()) return;
    value_ = toTimeSpan(innerValue<CircleTimeBackward>(nullptr, session(), location(), retrieveExternalProperty())) +
             toTimeSpan(innerValue<CircleTimeForward>(nullptr, session(), location(), retrieveExternalProperty()));
    addToCache();
}
int CircleTime::compareTo(const RouteProperty* other) const { return compareTimeSpans(this, other); }
QString CircleTime::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return timeSpanToString(v, format, provider);
}

QString CircleTimeBackward::maxWidthString() const { return valueToString(TimeSpan(23, 59, 59)); }
bool CircleTimeBackward::containsValue() const { return true; }
void CircleTimeBackward::calculate() {
    if (takeFromCache()) return;
    const Route& route = *session()->route();
    const LongLat loc0 = route.getLocationFromParameterizedLocation(location());
    ParameterizedLocation pl = location();
    double num = 0.0;
    double num2 = 0.0;
    OptPL pl2;
    while (true) {
        pl2 = route.getNextPLNode(pl, Dir::Backward);
        if (!pl2 || route.isFirstPLInSegment(*pl2)) break;
        const LongLat loc2 = route.getLocationFromParameterizedLocation(*pl2);
        num2 = LinearAlgebraUtil::distancePointToPointLongLat(loc2, loc0);
        if (num2 > distanceThreshold()) break;
        pl = *pl2;
        num = num2;
    }
    if (!pl2) pl2 = ParameterizedLocation(location().segmentIndex(), 0.0);
    ParameterizedLocation pl3;
    if (route.isFirstPLInSegment(*pl2)) {
        pl3 = *pl2;
    } else {
        const double num3 = (num2 - num == 0.0) ? 1.0 : ((distanceThreshold() - num) / (num2 - num));
        pl3 = ParameterizedLocation(pl2->segmentIndex(), pl.value() - num3 * (pl.value() - pl2->value()));
    }
    value_ = route.getTimeFromParameterizedLocation(location()) - route.getTimeFromParameterizedLocation(pl3);
    addToCache();
}
int CircleTimeBackward::compareTo(const RouteProperty* other) const { return compareTimeSpans(this, other); }
QString CircleTimeBackward::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return timeSpanToString(v, format, provider);
}

QString CircleTimeForward::maxWidthString() const { return valueToString(TimeSpan(23, 59, 59)); }
bool CircleTimeForward::containsValue() const { return true; }
void CircleTimeForward::calculate() {
    if (takeFromCache()) return;
    const Route& route = *session()->route();
    const LongLat loc0 = route.getLocationFromParameterizedLocation(location());
    ParameterizedLocation pl = location();
    double num = 0.0;
    double num2 = 0.0;
    OptPL pl2;
    while (true) {
        pl2 = route.getNextPLNode(pl, Dir::Forward);
        if (!pl2 || route.isLastPLInSegment(*pl2)) break;
        const LongLat loc2 = route.getLocationFromParameterizedLocation(*pl2);
        num2 = LinearAlgebraUtil::distancePointToPointLongLat(loc2, loc0);
        if (num2 > distanceThreshold()) break;
        pl = *pl2;
        num = num2;
    }
    if (!pl2) pl2 = ParameterizedLocation(location().segmentIndex(), waypointCount(route, location().segmentIndex()) - 1);
    ParameterizedLocation pl3;
    if (route.isLastPLInSegment(*pl2)) {
        pl3 = *pl2;
    } else {
        const double num3 = (num2 - num == 0.0) ? 1.0 : ((distanceThreshold() - num) / (num2 - num));
        pl3 = ParameterizedLocation(pl2->segmentIndex(), pl.value() + num3 * (pl2->value() - pl.value()));
    }
    value_ = route.getTimeFromParameterizedLocation(pl3) - route.getTimeFromParameterizedLocation(location());
    addToCache();
}
int CircleTimeForward::compareTo(const RouteProperty* other) const { return compareTimeSpans(this, other); }
QString CircleTimeForward::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return timeSpanToString(v, format, provider);
}

// ---------------------------------------------------------------- Direction, DirectionDeviationToNextLap
QString Direction::maxWidthString() const { return valueToString(999.0); }
bool Direction::containsValue() const { return true; }
void Direction::calculate() {
    if (takeFromCache()) return;
    value_ = fromOpt(session()->route()->getAttributeFromParameterizedLocation(WaypointAttribute::Direction, location()));
    addToCache();
}
int Direction::compareTo(const RouteProperty* other) const { return compareDoubles(this, other); }
QString Direction::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return doubleToString(v, format, provider, "{0:n0}");
}

QString DirectionDeviationToNextLap::maxWidthString() const { return valueToString(999.0); }
bool DirectionDeviationToNextLap::containsValue() const { return true; }
void DirectionDeviationToNextLap::calculate() {
    if (takeFromCache()) return;
    value_ = fromOpt(session()->route()->getAttributeFromParameterizedLocation(WaypointAttribute::DirectionDeviationToNextLap, location()));
    addToCache();
}
int DirectionDeviationToNextLap::compareTo(const RouteProperty* other) const { return compareDoubles(this, other); }
QString DirectionDeviationToNextLap::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return doubleToString(v, format, provider, "{0:n0}");
}

// ---------------------------------------------------------------- HeartRate
QString HeartRate::maxWidthString() const { return valueToString(999.0); }
bool HeartRate::containsValue() const { return containsAttr(session(), WaypointAttribute::HeartRate); }
void HeartRate::calculate() {
    if (takeFromCache()) return;
    value_ = fromOpt(session()->route()->getAttributeFromParameterizedLocation(WaypointAttribute::HeartRate, location()));
    addToCache();
}
QString HeartRate::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return nullableDoubleToString(v, format, provider, "{0:n0}");
}

// ---------------------------------------------------------------- ImageX, ImageY
QString ImageX::maxWidthString() const { return valueToString(9999); }
bool ImageX::containsValue() const { return true; }
void ImageX::calculate() {
    if (takeFromCache()) return;
    const auto p = session()->adjustedRoute()->getLocationFromParameterizedLocation(locations().location());
    value_ = p ? p->x : 0.0;
    addToCache();
}
QString ImageX::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return formatComposite(provider, format.isNull() ? QStringLiteral("{0:n0}") : format, v);
}

QString ImageY::maxWidthString() const { return valueToString(9999); }
bool ImageY::containsValue() const { return true; }
void ImageY::calculate() {
    if (takeFromCache()) return;
    const auto p = session()->adjustedRoute()->getLocationFromParameterizedLocation(locations().location());
    value_ = p ? p->y : 0.0;
    addToCache();
}
QString ImageY::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return formatComposite(provider, format.isNull() ? QStringLiteral("{0:n0}") : format, v);
}

// ---------------------------------------------------------------- Inclination
QString Inclination::maxWidthString() const { return valueToString(99.9); }
bool Inclination::containsValue() const { return containsAttr(session(), WaypointAttribute::Altitude); }
void Inclination::calculate() {
    if (takeFromCache()) return;
    value_ = fromOpt(session()->route()->getAttributeFromParameterizedLocation(WaypointAttribute::Inclination, location()));
    addToCache();
}
QString Inclination::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return signedNullableDoubleToString(v, format, provider, "{0:n1}");
}

// ---------------------------------------------------------------- LapNumber
QString LapNumber::maxWidthString() const { return valueToString(999); }
bool LapNumber::containsValue() const { return true; }
void LapNumber::calculate() {
    if (takeFromCache()) return;
    const Route& route = *session()->route();
    // Dictionary<DateTime,int> iterated in insertion order; lap times are sorted, so a sorted map gives the same order.
    std::vector<std::pair<DateTime, int>> dictionary;
    auto find = [&](const DateTime& t) -> std::pair<DateTime, int>* {
        for (auto& e : dictionary)
            if (e.first == t) return &e;
        return nullptr;
    };
    for (const DateTime& lapTime : route.lapTimes()) {
        auto e = find(lapTime);
        if (!e) {
            dictionary.emplace_back(lapTime, 0);
            e = &dictionary.back();
        }
        e->second++;
    }
    for (const auto& segment : route.segments()) {
        if (auto e = find(segment->firstWaypoint()->time())) e->second--;
    }
    std::vector<DateTime> list;
    for (const auto& [time, count] : dictionary)
        for (int i = 0; i < count; i++) list.push_back(time);
    const DateTime t = route.getTimeFromParameterizedLocation(location());
    int v = static_cast<int>(list.size()) - 1;
    for (size_t j = 0; j < list.size(); j++) {
        if (t <= list[j]) {
            v = static_cast<int>(j) + 1;
            break;
        }
    }
    value_ = v;
    addToCache();
}
int LapNumber::compareTo(const RouteProperty* other) const {
    const int a = toInt(value()), b = toInt(other->value());
    return a < b ? -1 : (a > b ? 1 : 0);
}
QString LapNumber::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return formatComposite(provider, format.isNull() ? QStringLiteral("{0}") : format, v);
}

// ---------------------------------------------------------------- Latitude, Longitude
QString Latitude::maxWidthString() const { return valueToString(-99.999999); }
bool Latitude::containsValue() const { return true; }
void Latitude::calculate() {
    if (takeFromCache()) return;
    value_ = fromOpt(session()->route()->getAttributeFromParameterizedLocation(WaypointAttribute::Latitude, location()));
    addToCache();
}
QString Latitude::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return formatComposite(provider, format.isNull() ? QStringLiteral("{0}") : format, v);
}

QString Longitude::maxWidthString() const { return valueToString(-999.999999); }
bool Longitude::containsValue() const { return true; }
void Longitude::calculate() {
    if (takeFromCache()) return;
    value_ = fromOpt(session()->route()->getAttributeFromParameterizedLocation(WaypointAttribute::Longitude, location()));
    addToCache();
}
QString Longitude::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return formatComposite(provider, format.isNull() ? QStringLiteral("{0}") : format, v);
}

// ---------------------------------------------------------------- Location
QString Location::maxWidthString() const { return valueToString(LongLat(179.9997222222222, 89.99972222222222)); }
bool Location::containsValue() const { return true; }
void Location::calculate() {
    if (takeFromCache()) return;
    value_ = session()->route()->getLocationFromParameterizedLocation(location());
    addToCache();
}
int Location::compareTo(const RouteProperty*) const { return 0; }
QString Location::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    const LongLat ll = std::holds_alternative<LongLat>(v) ? std::get<LongLat>(v) : LongLat();
    if (!provider) {
        const LongLatFormatter formatter(Strings::NorthAbbreviated(), Strings::SouthAbbreviated(), Strings::EastAbbreviated(),
                                         Strings::WestAbbreviated(), true, 0);
        return longLatToString(ll, formatter);
    }
    return formatComposite(provider, format.isNull() ? QStringLiteral("{0}") : format, ll);
}

// ---------------------------------------------------------------- MapReadingDuration
QString MapReadingDuration::maxWidthString() const { return yesNoMaxWidth(); }
bool MapReadingDuration::containsValue() const { return containsAttr(session(), WaypointAttribute::MapReadingDuration); }
void MapReadingDuration::calculate() {
    if (takeFromCache()) return;
    const Route& route = *session()->route();
    if (!route.containsWaypointAttribute(WaypointAttribute::MapReadingDuration)) {
        value_ = TimeSpan::zero();
    } else {
        const WaypointPtr w = waypointAt(route, location());
        const auto it = w->attributes().find(WaypointAttribute::MapReadingDuration);
        const std::optional<double> d = it != w->attributes().end() ? it->second : std::nullopt;
        value_ = TimeSpan::fromSeconds(d.value_or(0.0));
    }
    addToCache();
}
int MapReadingDuration::compareTo(const RouteProperty* other) const { return compareDoubles(this, other); }
QString MapReadingDuration::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    if (toTimeSpan(v) == TimeSpan::zero()) return QStringLiteral("-");
    if (!provider) return elapsedTimeString(toTimeSpan(v), 1);
    return formatComposite(provider, format.isNull() ? QStringLiteral("{0}") : format, toTimeSpan(v));
}

// ---------------------------------------------------------------- MapReadingState
QString MapReadingState::maxWidthString() const { return yesNoMaxWidth(); }
bool MapReadingState::containsValue() const { return containsAttr(session(), WaypointAttribute::MapReadingDuration); }
void MapReadingState::calculate() {
    if (takeFromCache()) return;
    const Route& route = *session()->route();
    if (!route.containsWaypointAttribute(WaypointAttribute::MapReadingDuration)) {
        value_ = false;
    } else {
        const auto a = route.getAttributeFromParameterizedLocation(WaypointAttribute::MapReadingState, location());
        value_ = a.has_value() && *a == 1.0;
    }
    addToCache();
}
int MapReadingState::compareTo(const RouteProperty* other) const { return compareDoubles(this, other); }
QString MapReadingState::valueToString(const RoutePropertyValue& v, const QString&, const IFormatProvider*) const {
    if (!containsValue()) return QStringLiteral("-");
    return toDouble(v) != 0.0 ? Strings::Yes() : Strings::No();
}

// ---------------------------------------------------------------- NextMapReadingStart, PreviousMapReadingEnd
namespace {
RoutePropertyValue mapReadingTimeAttribute(const SessionPtr& s, WaypointAttribute a, const ParameterizedLocation& pl) {
    const Route& route = *s->route();
    if (!route.containsWaypointAttribute(WaypointAttribute::MapReadingDuration)) return std::monostate{};
    const auto d = route.getAttributeFromParameterizedLocation(a, pl);
    if (!d) return std::monostate{};
    return TimeSpan::fromSeconds(*d);
}
QString nullableTimeSpanToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) {
    if (isNull(v)) return QStringLiteral("-");
    return timeSpanToString(v, format, provider);
}
}  // namespace

QString NextMapReadingStart::maxWidthString() const { return valueToString(TimeSpan(29, 59, 59)); }
bool NextMapReadingStart::containsValue() const { return containsAttr(session(), WaypointAttribute::MapReadingDuration); }
void NextMapReadingStart::calculate() {
    if (takeFromCache()) return;
    value_ = mapReadingTimeAttribute(session(), WaypointAttribute::NextMapReadingStart, location());
    addToCache();
}
int NextMapReadingStart::compareTo(const RouteProperty* other) const { return compareNullableTimeSpansNullLast(this, other); }
QString NextMapReadingStart::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return nullableTimeSpanToString(v, format, provider);
}

QString PreviousMapReadingEnd::maxWidthString() const { return valueToString(TimeSpan(29, 59, 59)); }
bool PreviousMapReadingEnd::containsValue() const { return containsAttr(session(), WaypointAttribute::MapReadingDuration); }
void PreviousMapReadingEnd::calculate() {
    if (takeFromCache()) return;
    value_ = mapReadingTimeAttribute(session(), WaypointAttribute::PreviousMapReadingEnd, location());
    addToCache();
}
int PreviousMapReadingEnd::compareTo(const RouteProperty* other) const { return compareNullableTimeSpansNullLast(this, other); }
QString PreviousMapReadingEnd::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return nullableTimeSpanToString(v, format, provider);
}

// ---------------------------------------------------------------- Pace, Speed
QString Pace::maxWidthString() const { return valueToString(TimeSpan(23, 59, 59)); }
bool Pace::containsValue() const { return true; }
void Pace::calculate() {
    if (takeFromCache()) return;
    // FastRoute: the original dereferences the nullable speed (.Value); a missing speed gives 0 here.
    value_ = ConvertUtil::toPace(session()->route()->getAttributeFromParameterizedLocation(WaypointAttribute::Speed, location()).value_or(0.0));
    addToCache();
}
int Pace::compareTo(const RouteProperty* other) const { return compareTimeSpans(this, other); }
QString Pace::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return timeSpanToString(v, format, provider);
}

QString Speed::maxWidthString() const { return valueToString(999.9); }
bool Speed::containsValue() const { return true; }
void Speed::calculate() {
    if (takeFromCache()) return;
    value_ = fromOpt(session()->route()->getAttributeFromParameterizedLocation(WaypointAttribute::Speed, location()));
    addToCache();
}
QString Speed::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return doubleToString(v, format, provider, "{0:n1}");
}

// ---------------------------------------------------------------- Time
QString Time::maxWidthString() const { return valueToString(DateTime(2000, 1, 1, 23, 59, 59, 0, DateTimeKind::Local)); }
bool Time::containsValue() const { return true; }
void Time::calculate() {
    if (takeFromCache()) return;
    value_ = session()->route()->getTimeFromParameterizedLocation(location());
    addToCache();
}
int Time::compareTo(const RouteProperty* other) const {
    const DateTime a = toDateTime(value()), b = toDateTime(other->value());
    return a < b ? -1 : (a > b ? 1 : 0);
}
QString Time::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    if (!provider) {
        numeric::TimeConverter tc(numeric::TimeConverter::TimeConverterType::TimeOfDay);
        return tc.toString(toDateTime(v));
    }
    return formatComposite(provider, format.isNull() ? QStringLiteral("{0}") : format, toDateTime(v));
}

}  // namespace fr::rp
