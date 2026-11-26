// Span route properties (value between two locations).
#include "core/LapType.h"
#include "core/routeproperties/RoutePropertiesInternal.h"
#include "core/routeproperties/RoutePropertyCacheManager.h"

namespace fr::rp {

using namespace detail;
using MRS = fr::MapReadingState;

namespace {
bool containsAttr(const SessionPtr& s, WaypointAttribute a) { return s->route()->containsWaypointAttribute(a); }

// Advances pl to the next node, clamped to end. Returns false when there is no next node
// (FastRoute: the original would dereference null there).
bool advance(const Route& route, ParameterizedLocation& pl, const ParameterizedLocation& end) {
    const OptPL next = route.getNextPLNode(pl, Dir::Forward);
    if (!next) return false;
    pl = *next;
    if (pl > end) pl = end;
    return true;
}

enum class NodeType { Begin, Intermediate, End };
struct Node {
    double value = 0.0;
    DateTime time;
    NodeType nodeType = NodeType::Intermediate;
};

// Time weight of node i (see AverageHeartRate / AverageDirectionDeviationToNextLap).
double nodeWeight(const std::vector<Node>& list, size_t i) {
    // FastRoute: index guards (the original throws for single-node lists).
    auto diff = [&](size_t a, size_t b) { return (list[a].time - list[b].time).totalSeconds() / 2.0; };
    switch (list[i].nodeType) {
        case NodeType::Begin: return i + 1 < list.size() ? diff(i + 1, i) : 0.0;
        case NodeType::End: return i >= 1 ? diff(i, i - 1) : 0.0;
        case NodeType::Intermediate: return (i >= 1 ? diff(i, i - 1) : 0.0) + (i + 1 < list.size() ? diff(i + 1, i) : 0.0);
    }
    return 0.0;
}

// Sum over the segments in [start, end] of f(segmentStartPL, segmentEndPL).
template <typename F>
void forEachSegmentPart(const Route& route, const ParameterizedLocation& start, const ParameterizedLocation& end, F f) {
    for (int i = start.segmentIndex(); i <= end.segmentIndex(); i++) {
        ParameterizedLocation pl0(i, 0.0);
        ParameterizedLocation pl1(i, waypointCount(route, i) - 1);
        if (pl0 < start) pl0 = start;
        if (pl1 > end) pl1 = end;
        if (!f(pl0, pl1)) break;
    }
}
}  // namespace

// ---------------------------------------------------------------- AltitudeDifference
QString AltitudeDifference::maxWidthString() const { return valueToString(9999.0); }
bool AltitudeDifference::containsValue() const { return containsAttr(session(), WaypointAttribute::Altitude); }
void AltitudeDifference::calculate() {
    if (takeFromCache()) return;
    const Route& route = *session()->route();
    std::optional<double> num = 0.0;
    forEachSegmentPart(route, start(), end(), [&](const ParameterizedLocation& pl0, const ParameterizedLocation& pl1) {
        const auto a0 = route.getAttributeFromParameterizedLocation(WaypointAttribute::Altitude, pl0);
        const auto a1 = route.getAttributeFromParameterizedLocation(WaypointAttribute::Altitude, pl1);
        if (!a0 || !a1) {
            num.reset();
            return false;
        }
        *num += *a1 - *a0;
        return true;
    });
    value_ = fromOpt(num);
    addToCache();
}
QString AltitudeDifference::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return signedNullableDoubleToString(v, format, provider, "{0:n0}");
}

// ---------------------------------------------------------------- Ascent, Descent
namespace {
// Shared implementation of Ascent (ascent = true) and Descent.
RoutePropertyValue calculateAscentDescent(const RouteSpanProperty& p, const SessionPtr& session, const RoutePropertyCacheManagerPtr& cacheManager,
                                          bool ascent) {
    const Route& route = *session->route();
    double num = 0.0;
    OptPL pl = p.start();
    std::optional<double> num2 = 0.0;
    if (cacheManager) {
        const RoutePropertyPtr lastAdded = cacheManager->getLastAdded(p.typeName(), p.locations());
        if (lastAdded) {
            if (!isNull(lastAdded->value())) num = toDouble(lastAdded->value());
            const ParameterizedLocation last = lastAdded->locations().isSpan() ? *lastAdded->locations().end() : *lastAdded->locations().location();
            num2 = route.getAttributeFromParameterizedLocation(WaypointAttribute::Altitude, last);
            pl = route.getNextPLNode(last, Dir::Forward);
        }
    }
    while (pl && *pl <= p.end()) {
        const auto a = route.getAttributeFromParameterizedLocation(WaypointAttribute::Altitude, *pl);
        if (*pl != p.start() && !route.isFirstPLInSegment(*pl)) {
            if (!a) return std::monostate{};
            if (ascent) {
                if (num2 && *a > *num2) num += *a - *num2;
            } else {
                if (num2 && *a < *num2) num += *num2 - *a;
            }
        }
        num2 = a;
        if (*pl >= p.end()) break;
        pl = route.getNextPLNode(*pl, Dir::Forward);
        if (pl && *pl > p.end()) pl = p.end();
    }
    return num;
}
}  // namespace

QString Ascent::maxWidthString() const { return valueToString(9999.0); }
bool Ascent::containsValue() const { return containsAttr(session(), WaypointAttribute::Altitude); }
void Ascent::calculate() {
    if (takeFromCache()) return;
    value_ = calculateAscentDescent(*this, session(), cacheManager(), true);
    if (isNull(value_)) return;  // the original returns without caching
    addToCache();
}
QString Ascent::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return nullableDoubleToString(v, format, provider, "{0:n0}");
}

QString Descent::maxWidthString() const { return valueToString(9999.0); }
bool Descent::containsValue() const { return containsAttr(session(), WaypointAttribute::Altitude); }
void Descent::calculate() {
    if (takeFromCache()) return;
    value_ = calculateAscentDescent(*this, session(), cacheManager(), false);
    if (isNull(value_)) return;
    addToCache();
}
QString Descent::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return nullableDoubleToString(v, format, provider, "{0:n0}");
}

// ---------------------------------------------------------------- AverageDirectionDeviationToNextLap
QString AverageDirectionDeviationToNextLap::maxWidthString() const { return valueToString(999.0); }
bool AverageDirectionDeviationToNextLap::containsValue() const { return true; }
void AverageDirectionDeviationToNextLap::calculate() {
    if (takeFromCache()) return;
    const Route& route = *session()->route();
    ParameterizedLocation pl = start();
    std::vector<Node> list;
    while (pl <= end()) {
        const auto a = route.getAttributeFromParameterizedLocation(WaypointAttribute::DirectionDeviationToNextLap, pl);
        NodeType nodeType = NodeType::Intermediate;
        if (route.isFirstPLInSegment(pl)) nodeType = NodeType::Begin;
        if (route.isLastPLInSegment(pl)) nodeType = NodeType::End;
        list.push_back(Node{a.value_or(0.0), route.getTimeFromParameterizedLocation(pl), nodeType});
        if (pl >= end()) break;
        if (!advance(route, pl, end())) break;
    }
    if (!list.empty()) {
        list.front().nodeType = NodeType::Begin;
        list.back().nodeType = NodeType::End;
    }
    double num = 0.0, num2 = 0.0;
    for (size_t i = 0; i < list.size(); i++) {
        const double w = nodeWeight(list, i);
        num += w * list[i].value;
        num2 += w;
    }
    value_ = num2 == 0.0 ? 0.0 : num / num2;
    addToCache();
}
QString AverageDirectionDeviationToNextLap::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return doubleToString(v, format, provider, "{0:n0}");
}

// ---------------------------------------------------------------- AverageHeartRate
QString AverageHeartRate::maxWidthString() const { return valueToString(999.0); }
bool AverageHeartRate::containsValue() const { return containsAttr(session(), WaypointAttribute::HeartRate); }
void AverageHeartRate::calculate() {
    // (no cache lookup in the original)
    const Route& route = *session()->route();
    ParameterizedLocation pl = start();
    std::vector<Node> list;
    while (pl <= end()) {
        const auto hr = route.getAttributeFromParameterizedLocation(WaypointAttribute::HeartRate, pl);
        if (!hr) {
            value_ = std::monostate{};
            return;
        }
        NodeType nodeType = NodeType::Intermediate;
        if (route.isFirstPLInSegment(pl)) nodeType = NodeType::Begin;
        if (route.isLastPLInSegment(pl)) nodeType = NodeType::End;
        list.push_back(Node{*hr, route.getTimeFromParameterizedLocation(pl), nodeType});
        if (pl >= end()) break;
        if (!advance(route, pl, end())) break;
    }
    if (!list.empty()) {
        list.front().nodeType = NodeType::Begin;
        list.back().nodeType = NodeType::End;
    }
    double num = 0.0, num2 = 0.0;
    for (size_t i = 1; i < list.size(); i++) {  // sic: starts at 1
        const double w = nodeWeight(list, i);
        num += w * list[i].value / 60.0;
        num2 += w;
    }
    value_ = num2 == 0.0 ? 0.0 : num / num2 * 60.0;
    addToCache();
}
QString AverageHeartRate::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return nullableDoubleToString(v, format, provider, "{0:n0}");
}

// ---------------------------------------------------------------- AverageInclination
QString AverageInclination::maxWidthString() const { return valueToString(99.9); }
bool AverageInclination::containsValue() const { return containsAttr(session(), WaypointAttribute::Altitude); }
void AverageInclination::calculate() {
    if (takeFromCache()) return;
    const double x = toDouble(innerValue<RouteDistance>(nullptr, session(), start(), end(), retrieveExternalProperty()));
    const auto num = toOptionalDouble(innerValue<AltitudeDifference>(nullptr, session(), start(), end(), retrieveExternalProperty()));
    if (num) value_ = LinearAlgebraUtil::toDegrees(std::atan2(*num, x));
    else value_ = std::monostate{};
    addToCache();
}
QString AverageInclination::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return signedNullableDoubleToString(v, format, provider, "{0:n1}");
}

// ---------------------------------------------------------------- AverageMapReadingTime
QString AverageMapReadingTime::maxWidthString() const { return valueToString(TimeSpan(0, 9, 59)); }
bool AverageMapReadingTime::containsValue() const { return containsAttr(session(), WaypointAttribute::MapReadingDuration); }
void AverageMapReadingTime::calculate() {
    if (takeFromCache()) return;
    if (!session()->route()->containsWaypointAttribute(WaypointAttribute::MapReadingDuration)) {
        value_ = TimeSpan::zero();
    } else {
        const TimeSpan t = toTimeSpan(innerValue<MapReadingDurationInSpan>(nullptr, session(), locations(), retrieveExternalProperty()));
        const int num = toInt(innerValue<NumberOfMapReadings>(nullptr, session(), locations(), retrieveExternalProperty()));
        value_ = num == 0 ? TimeSpan::zero() : TimeSpan::fromSeconds(t.totalSeconds() / num);
    }
    addToCache();
}
int AverageMapReadingTime::compareTo(const RouteProperty* other) const { return compareTimeSpans(this, other); }
QString AverageMapReadingTime::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    if (toTimeSpan(v) == TimeSpan::zero()) return QStringLiteral("-");
    if (!provider) return elapsedTimeString(toTimeSpan(v), 1);
    return formatComposite(provider, format.isNull() ? QStringLiteral("{0}") : format, toTimeSpan(v));
}

// ---------------------------------------------------------------- AveragePaceWhen(Not)ReadingMap
namespace {
// notReading = true: AveragePaceWhenNotReadingMap, else AveragePaceWhenReadingMap.
RoutePropertyValue calculateAveragePaceWhenReadingMap(const RouteSpanProperty& p, const SessionPtr& session, bool notReading) {
    const Route& route = *session->route();
    if (!route.containsWaypointAttribute(WaypointAttribute::MapReadingDuration)) return std::monostate{};
    const ParameterizedLocation s = *p.locations().start();
    const ParameterizedLocation e = *p.locations().end();
    ParameterizedLocation pl = s;
    DateTime dateTime;
    double num = 0.0;
    TimeSpan zero = TimeSpan::zero();
    double num2 = 0.0;
    const MRS startState = notReading ? MRS::EndReading : MRS::StartReading;
    const MRS endState = notReading ? MRS::StartReading : MRS::EndReading;
    const MRS ongoingState = notReading ? MRS::NotReading : MRS::Reading;
    while (true) {
        const WaypointPtr w = waypointAt(route, pl);
        const auto state = w->mapReadingState();
        if (state == startState || (state == ongoingState && pl == s)) {
            dateTime = w->time();
            num = w->attributes().at(WaypointAttribute::Distance).value_or(0.0);
        }
        if ((state == endState && pl != s) || (state == ongoingState && pl == e)) {
            zero += w->time() - dateTime;
            num2 += w->attributes().at(WaypointAttribute::Distance).value_or(0.0) - num;
        }
        if (pl >= e) break;
        if (!advance(route, pl, e)) break;
    }
    if (num2 == 0.0) return std::monostate{};
    const double seconds = notReading ? std::min(86400.0, zero.totalSeconds()) : zero.totalSeconds();
    return TimeSpan::fromSeconds(seconds / (num2 / 1000.0));
}

}  // namespace

QString AveragePaceWhenNotReadingMap::maxWidthString() const { return valueToString(TimeSpan(999, 59, 59)); }
bool AveragePaceWhenNotReadingMap::containsValue() const { return containsAttr(session(), WaypointAttribute::MapReadingDuration); }
void AveragePaceWhenNotReadingMap::calculate() {
    if (takeFromCache()) return;
    value_ = calculateAveragePaceWhenReadingMap(*this, session(), true);
    addToCache();
}
int AveragePaceWhenNotReadingMap::compareTo(const RouteProperty* other) const { return compareNullableTimeSpansMax(this, other); }
QString AveragePaceWhenNotReadingMap::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return nullableTimeSpanToString(v, format, provider);
}

QString AveragePaceWhenReadingMap::maxWidthString() const { return valueToString(TimeSpan(999, 59, 59)); }
bool AveragePaceWhenReadingMap::containsValue() const { return containsAttr(session(), WaypointAttribute::MapReadingDuration); }
void AveragePaceWhenReadingMap::calculate() {
    if (takeFromCache()) return;
    value_ = calculateAveragePaceWhenReadingMap(*this, session(), false);
    addToCache();
}
int AveragePaceWhenReadingMap::compareTo(const RouteProperty* other) const { return compareNullableTimeSpansMax(this, other); }
QString AveragePaceWhenReadingMap::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return nullableTimeSpanToString(v, format, provider);
}

// ---------------------------------------------------------------- AverageRoutePace/Speed, AverageStraightLinePace/Speed
QString AverageRoutePace::maxWidthString() const { return valueToString(TimeSpan(999, 59, 59)); }
bool AverageRoutePace::containsValue() const { return true; }
void AverageRoutePace::calculate() {
    if (takeFromCache()) return;
    value_ = ConvertUtil::toPace(toDouble(innerValue<AverageRouteSpeed>(nullptr, session(), start(), end(), retrieveExternalProperty())));
    addToCache();
}
int AverageRoutePace::compareTo(const RouteProperty* other) const { return compareTimeSpans(this, other); }
QString AverageRoutePace::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return timeSpanToString(v, format, provider);
}

QString AverageRouteSpeed::maxWidthString() const { return valueToString(999.9); }
bool AverageRouteSpeed::containsValue() const { return true; }
void AverageRouteSpeed::calculate() {
    if (takeFromCache()) return;
    const double num = toDouble(innerValue<RouteDistance>(nullptr, session(), start(), end(), retrieveExternalProperty()));
    const TimeSpan t = toTimeSpan(innerValue<ElapsedTime>(nullptr, session(), start(), end(), retrieveExternalProperty()));
    value_ = t.totalSeconds() == 0.0 ? 0.0 : 3.6 * num / t.totalSeconds();
    addToCache();
}
QString AverageRouteSpeed::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return doubleToString(v, format, provider, "{0:n1}");
}

QString AverageStraightLinePace::maxWidthString() const { return valueToString(TimeSpan(999, 59, 59)); }
bool AverageStraightLinePace::containsValue() const { return true; }
void AverageStraightLinePace::calculate() {
    if (takeFromCache()) return;
    value_ = ConvertUtil::toPace(toDouble(innerValue<AverageStraightLineSpeed>(nullptr, session(), start(), end(), retrieveExternalProperty())));
    addToCache();
}
int AverageStraightLinePace::compareTo(const RouteProperty* other) const { return compareTimeSpans(this, other); }
QString AverageStraightLinePace::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return timeSpanToString(v, format, provider);
}

QString AverageStraightLineSpeed::maxWidthString() const { return valueToString(999.9); }
bool AverageStraightLineSpeed::containsValue() const { return true; }
void AverageStraightLineSpeed::calculate() {
    if (takeFromCache()) return;
    const double num = toDouble(innerValue<StraightLineDistance>(nullptr, session(), start(), end(), retrieveExternalProperty()));
    const TimeSpan t = toTimeSpan(innerValue<ElapsedTime>(nullptr, session(), start(), end(), retrieveExternalProperty()));
    value_ = t.totalSeconds() == 0.0 ? 0.0 : 3.6 * num / t.totalSeconds();
    addToCache();
}
QString AverageStraightLineSpeed::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return doubleToString(v, format, provider, "{0:n1}");
}

// ---------------------------------------------------------------- AverageTimeBetweenMapReadings
QString AverageTimeBetweenMapReadings::maxWidthString() const { return valueToString(TimeSpan(0, 9, 59)); }
bool AverageTimeBetweenMapReadings::containsValue() const { return containsAttr(session(), WaypointAttribute::MapReadingDuration); }
void AverageTimeBetweenMapReadings::calculate() {
    if (takeFromCache()) return;
    const Route& route = *session()->route();
    if (!route.containsWaypointAttribute(WaypointAttribute::MapReadingDuration)) {
        value_ = TimeSpan::zero();
    } else {
        const ParameterizedLocation e = *locations().end();
        ParameterizedLocation pl = *locations().start();
        std::optional<DateTime> dateTime;
        TimeSpan zero = TimeSpan::zero();
        int num = 0;
        while (true) {
            if (pl.value() == 0.0) dateTime.reset();
            const WaypointPtr w = waypointAt(route, pl);
            if (w->mapReadingState() == MRS::EndReading) dateTime = w->time();
            if (w->mapReadingState() == MRS::StartReading && dateTime) {
                zero += w->time() - *dateTime;
                num++;
            }
            if (pl >= e) break;
            pl = pl.nextNode();  // C# ++parameterizedLocation
            if (pl > e) pl = e;
        }
        value_ = TimeSpan(num == 0 ? 0 : zero.ticks() / num);
    }
    addToCache();
}
int AverageTimeBetweenMapReadings::compareTo(const RouteProperty* other) const { return compareTimeSpans(this, other); }
QString AverageTimeBetweenMapReadings::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    if (toTimeSpan(v) == TimeSpan::zero()) return QStringLiteral("-");
    if (!provider) return elapsedTimeString(toTimeSpan(v), 1);
    return formatComposite(provider, format.isNull() ? QStringLiteral("{0}") : format, toTimeSpan(v));
}

// ---------------------------------------------------------------- CircleTimeAtEndOfSpan / AtStartOfSpan / InSpan
QString CircleTimeAtEndOfSpan::maxWidthString() const { return valueToString(TimeSpan(29, 59, 59)); }
bool CircleTimeAtEndOfSpan::containsValue() const { return true; }
void CircleTimeAtEndOfSpan::calculate() {
    if (takeFromCache()) return;
    const Route& route = *session()->route();
    const LongLat loc0 = route.getLocationFromParameterizedLocation(end());
    ParameterizedLocation pl = end();
    double num = 0.0, num2 = 0.0;
    OptPL pl2;
    while (true) {
        pl2 = route.getNextPLNode(pl, Dir::Backward);
        if (!pl2 || route.isFirstPLInSegment(*pl2) || *pl2 < start()) break;
        num2 = LinearAlgebraUtil::distancePointToPointLongLat(route.getLocationFromParameterizedLocation(*pl2), loc0);
        if (num2 > distanceThreshold()) break;
        pl = *pl2;
        num = num2;
    }
    if (!pl2) pl2 = ParameterizedLocation(start().segmentIndex(), 0.0);
    ParameterizedLocation pl3;
    if (route.isFirstPLInSegment(*pl2)) {
        pl3 = *pl2;
    } else if (*pl2 < start()) {
        pl3 = start();
    } else {
        const double num3 = (num2 - num == 0.0) ? 1.0 : ((distanceThreshold() - num) / (num2 - num));
        pl3 = ParameterizedLocation(pl2->segmentIndex(), pl.value() - num3 * (pl.value() - pl2->value()));
    }
    value_ = route.getTimeFromParameterizedLocation(end()) - route.getTimeFromParameterizedLocation(pl3);
    addToCache();
}
int CircleTimeAtEndOfSpan::compareTo(const RouteProperty* other) const { return compareTimeSpans(this, other); }
QString CircleTimeAtEndOfSpan::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return timeSpanToString(v, format, provider);
}

QString CircleTimeAtStartOfSpan::maxWidthString() const { return valueToString(TimeSpan(29, 59, 59)); }
bool CircleTimeAtStartOfSpan::containsValue() const { return true; }
void CircleTimeAtStartOfSpan::calculate() {
    if (takeFromCache()) return;
    const Route& route = *session()->route();
    const LongLat loc0 = route.getLocationFromParameterizedLocation(start());
    ParameterizedLocation pl = start();
    double num = 0.0, num2 = 0.0;
    OptPL pl2;
    while (true) {
        pl2 = route.getNextPLNode(pl, Dir::Forward);
        if (!pl2 || route.isLastPLInSegment(*pl2) || *pl2 > end()) break;
        num2 = LinearAlgebraUtil::distancePointToPointLongLat(route.getLocationFromParameterizedLocation(*pl2), loc0);
        if (num2 > distanceThreshold()) break;
        pl = *pl2;
        num = num2;
    }
    if (!pl2) pl2 = ParameterizedLocation(start().segmentIndex(), waypointCount(route, start().segmentIndex()) - 1);
    ParameterizedLocation pl3;
    if (route.isLastPLInSegment(*pl2)) {
        pl3 = *pl2;
    } else if (*pl2 > end()) {
        pl3 = end();
    } else {
        const double num3 = (num2 - num == 0.0) ? 1.0 : ((distanceThreshold() - num) / (num2 - num));
        pl3 = ParameterizedLocation(pl2->segmentIndex(), pl.value() + num3 * (pl2->value() - pl.value()));
    }
    value_ = route.getTimeFromParameterizedLocation(pl3) - route.getTimeFromParameterizedLocation(start());
    addToCache();
}
int CircleTimeAtStartOfSpan::compareTo(const RouteProperty* other) const { return compareTimeSpans(this, other); }
QString CircleTimeAtStartOfSpan::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return timeSpanToString(v, format, provider);
}

QString CircleTimeInSpan::maxWidthString() const { return valueToString(TimeSpan(29, 59, 59)); }
bool CircleTimeInSpan::containsValue() const { return true; }
void CircleTimeInSpan::calculate() {
    if (takeFromCache()) return;
    value_ = toTimeSpan(innerValue<CircleTimeAtStartOfSpan>(nullptr, session(), start(), end(), retrieveExternalProperty())) +
             toTimeSpan(innerValue<CircleTimeAtEndOfSpan>(nullptr, session(), start(), end(), retrieveExternalProperty()));
    addToCache();
}
int CircleTimeInSpan::compareTo(const RouteProperty* other) const { return compareTimeSpans(this, other); }
QString CircleTimeInSpan::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return timeSpanToString(v, format, provider);
}

// ---------------------------------------------------------------- ElapsedTime
QString ElapsedTime::maxWidthString() const { return valueToString(TimeSpan(29, 59, 59)); }
bool ElapsedTime::containsValue() const { return true; }
void ElapsedTime::calculate() {
    if (takeFromCache()) return;
    const Route& route = *session()->route();
    TimeSpan t;
    forEachSegmentPart(route, start(), end(), [&](const ParameterizedLocation& pl0, const ParameterizedLocation& pl1) {
        t += route.getTimeFromParameterizedLocation(pl1) - route.getTimeFromParameterizedLocation(pl0);
        return true;
    });
    value_ = t;
    addToCache();
}
int ElapsedTime::compareTo(const RouteProperty* other) const { return compareTimeSpans(this, other); }
QString ElapsedTime::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return timeSpanToString(v, format, provider);
}

// ---------------------------------------------------------------- MapReadingDurationInSpan
QString MapReadingDurationInSpan::maxWidthString() const { return valueToString(TimeSpan(0, 9, 59)); }
bool MapReadingDurationInSpan::containsValue() const { return containsAttr(session(), WaypointAttribute::MapReadingDuration); }
void MapReadingDurationInSpan::calculate() {
    if (takeFromCache()) return;
    const Route& route = *session()->route();
    if (!route.containsWaypointAttribute(WaypointAttribute::MapReadingDuration)) {
        value_ = TimeSpan::zero();
    } else {
        const ParameterizedLocation s = *locations().start();
        const ParameterizedLocation e = *locations().end();
        ParameterizedLocation pl = s;
        DateTime dateTime;
        TimeSpan zero = TimeSpan::zero();
        while (true) {
            const WaypointPtr w = waypointAt(route, pl);
            const auto state = w->mapReadingState();
            if (state == MRS::StartReading || (state == MRS::Reading && pl == s)) dateTime = w->time();
            if ((state == MRS::EndReading && pl != s) || (state == MRS::Reading && pl == e)) zero += w->time() - dateTime;
            if (pl >= e) break;
            if (!advance(route, pl, e)) break;
        }
        value_ = zero;
    }
    addToCache();
}
int MapReadingDurationInSpan::compareTo(const RouteProperty* other) const { return compareTimeSpans(this, other); }
QString MapReadingDurationInSpan::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    if (!containsValue()) return QStringLiteral("-");
    return timeSpanToString(v, format, provider);
}

// ---------------------------------------------------------------- MapReadingPercentage
QString MapReadingPercentage::maxWidthString() const { return valueToString(1); }
bool MapReadingPercentage::containsValue() const { return containsAttr(session(), WaypointAttribute::MapReadingDuration); }
void MapReadingPercentage::calculate() {
    if (takeFromCache()) return;
    if (!session()->route()->containsWaypointAttribute(WaypointAttribute::MapReadingDuration)) {
        value_ = 0.0;
    } else {
        const TimeSpan t = toTimeSpan(innerValue<MapReadingDurationInSpan>(nullptr, session(), locations(), retrieveExternalProperty()));
        const TimeSpan t2 = toTimeSpan(innerValue<ElapsedTime>(nullptr, session(), locations(), retrieveExternalProperty()));
        value_ = t.totalSeconds() / t2.totalSeconds();
    }
    addToCache();
}
// FastRoute: the original casts the double values to TimeSpan (throws); compares the doubles instead.
int MapReadingPercentage::compareTo(const RouteProperty* other) const { return compareDoubles(this, other); }
QString MapReadingPercentage::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    if (!containsValue()) return QStringLiteral("-");
    return formatComposite(provider, format.isNull() ? QStringLiteral("{0:p1}") : format, toDouble(v));
}

// ---------------------------------------------------------------- MaxHeartRate, MinHeartRate
namespace {
RoutePropertyValue calculateMinMaxHeartRate(const RouteSpanProperty& p, const SessionPtr& session, const RoutePropertyCacheManagerPtr& cacheManager,
                                            bool max, bool& returnedEarly) {
    const Route& route = *session->route();
    std::optional<double> num;
    OptPL pl = p.start();
    returnedEarly = false;
    if (cacheManager) {
        const RoutePropertyPtr lastAdded = cacheManager->getLastAdded(p.typeName(), p.locations());
        if (lastAdded) {
            if (!isNull(lastAdded->value())) num = toDouble(lastAdded->value());
            const ParameterizedLocation last = lastAdded->locations().isSpan() ? *lastAdded->locations().end() : *lastAdded->locations().location();
            pl = route.getNextPLNode(last, Dir::Forward);
        }
    }
    while (pl && *pl <= p.end()) {
        const auto hr = route.getAttributeFromParameterizedLocation(WaypointAttribute::HeartRate, *pl);
        if (!hr) {
            returnedEarly = true;
            return std::monostate{};
        }
        if (!num || (max ? *hr > *num : *hr < *num)) num = *hr;
        if (*pl >= p.end()) break;
        pl = route.getNextPLNode(*pl, Dir::Forward);
        if (pl && *pl > p.end()) pl = p.end();
    }
    return fromOpt(num);
}
}  // namespace

QString MaxHeartRate::maxWidthString() const { return valueToString(999.0); }
bool MaxHeartRate::containsValue() const { return containsAttr(session(), WaypointAttribute::HeartRate); }
void MaxHeartRate::calculate() {
    if (takeFromCache()) return;
    bool early = false;
    value_ = calculateMinMaxHeartRate(*this, session(), cacheManager(), true, early);
    if (!early) addToCache();
}
QString MaxHeartRate::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return nullableDoubleToString(v, format, provider, "{0:n0}");
}

QString MinHeartRate::maxWidthString() const { return valueToString(999.0); }
bool MinHeartRate::containsValue() const { return containsAttr(session(), WaypointAttribute::HeartRate); }
void MinHeartRate::calculate() {
    if (takeFromCache()) return;
    bool early = false;
    value_ = calculateMinMaxHeartRate(*this, session(), cacheManager(), false, early);
    if (!early) addToCache();
}
QString MinHeartRate::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return nullableDoubleToString(v, format, provider, "{0:n0}");
}

// ---------------------------------------------------------------- NumberOfMapReadings
QString NumberOfMapReadings::maxWidthString() const { return valueToString(9999); }
bool NumberOfMapReadings::containsValue() const { return containsAttr(session(), WaypointAttribute::MapReadingDuration); }
void NumberOfMapReadings::calculate() {
    if (takeFromCache()) return;
    const Route& route = *session()->route();
    if (!route.containsWaypointAttribute(WaypointAttribute::MapReadingDuration)) {
        value_ = 0;
    } else {
        int num = 0;
        const ParameterizedLocation s = *locations().start();
        const ParameterizedLocation e = *locations().end();
        ParameterizedLocation pl = s;
        while (true) {
            const WaypointPtr w = waypointAt(route, pl);
            const auto state = w->mapReadingState();
            if (state == MRS::StartReading || (state == MRS::Reading && pl == s)) num++;
            if (pl >= e) break;
            if (!advance(route, pl, e)) break;
        }
        value_ = num;
    }
    addToCache();
}
int NumberOfMapReadings::compareTo(const RouteProperty* other) const {
    const int a = toInt(value()), b = toInt(other->value());
    return a < b ? -1 : (a > b ? 1 : 0);
}
QString NumberOfMapReadings::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    if (!containsValue()) return QStringLiteral("-");
    return formatComposite(provider, format.isNull() ? QStringLiteral("{0}") : format, v);
}

// ---------------------------------------------------------------- RouteDistance
QString RouteDistance::maxWidthString() const { return valueToString(99999); }
bool RouteDistance::containsValue() const { return true; }
void RouteDistance::calculate() {
    if (takeFromCache()) return;
    const Route& route = *session()->route();
    const double endDistance = route.getAttributeFromParameterizedLocation(WaypointAttribute::Distance, end()).value_or(0.0);
    if (start() == ParameterizedLocation::start()) value_ = endDistance;
    else value_ = endDistance - route.getAttributeFromParameterizedLocation(WaypointAttribute::Distance, start()).value_or(0.0);
    addToCache();
}
QString RouteDistance::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return doubleToString(v, format, provider, "{0:n0}");
}

// ---------------------------------------------------------------- RouteToStraightLine
QString RouteToStraightLine::maxWidthString() const { return valueToString(9.999); }
bool RouteToStraightLine::containsValue() const { return true; }
void RouteToStraightLine::calculate() {
    if (takeFromCache()) return;
    const double num = toDouble(innerValue<RouteDistance>(nullptr, session(), start(), end(), retrieveExternalProperty()));
    const double num2 = toDouble(innerValue<StraightLineDistance>(nullptr, session(), start(), end(), retrieveExternalProperty()));
    value_ = num2 != 0.0 ? (num - num2) / num2 : 0.0;
    addToCache();
}
QString RouteToStraightLine::valueToString(const RoutePropertyValue& v, const QString&, const IFormatProvider*) const {
    return formatValueDefault(QStringLiteral("p1"), toDouble(v));
}

// ---------------------------------------------------------------- StraightLineDistance
QString StraightLineDistance::maxWidthString() const { return valueToString(99999); }
bool StraightLineDistance::containsValue() const { return true; }
void StraightLineDistance::calculate() {
    if (takeFromCache()) return;
    const Route& route = *session()->route();
    const auto& lapTimes = route.lapTimes();
    double num = 0.0;
    const DateTime t0 = route.getTimeFromParameterizedLocation(start());
    const DateTime t1 = route.getTimeFromParameterizedLocation(end());
    for (size_t i = 0; i < lapTimes.size() && lapTimes[i] < t1 && i + 1 < lapTimes.size(); i++) {
        const OptPL lapStartPL = route.getParameterizedLocationFromTime(lapTimes[i]);
        const OptPL lapEndPL = route.getParameterizedLocationFromTime(lapTimes[i + 1]);
        OptPL pl;
        if (t0 >= lapTimes[i] && t0 < lapTimes[i + 1]) pl = start();
        else if (t0 < lapTimes[i]) pl = lapStartPL;
        OptPL pl2;
        if (t1 >= lapTimes[i] && t1 < lapTimes[i + 1]) pl2 = end();
        else if (t1 >= lapTimes[i + 1]) pl2 = lapEndPL;
        if (!pl || !pl2 || !lapStartPL || !lapEndPL) continue;
        for (int j = pl->segmentIndex(); j <= pl2->segmentIndex(); j++) {
            // (the original computes clamped segment PLs here but does not use them)
            const LongLat l0 = route.getLocationFromParameterizedLocation(*lapStartPL);
            const LongLat l1 = route.getLocationFromParameterizedLocation(*lapEndPL);
            const LongLat projectionOrigin = l0 / 2.0 + l1 / 2.0;
            const PointD p = route.getLocationFromParameterizedLocation(*pl).project(projectionOrigin);
            const PointD p2 = route.getLocationFromParameterizedLocation(*pl2).project(projectionOrigin);
            const PointD lp0 = l0.project(projectionOrigin);
            const PointD lp1 = l1.project(projectionOrigin);
            double lineParameter = 0.0, lineParameter2 = 0.0;
            LinearAlgebraUtil::closestDistancePointToLine(p, lp0, lp1, lineParameter);
            LinearAlgebraUtil::closestDistancePointToLine(p2, lp0, lp1, lineParameter2);
            lineParameter = std::max(0.0, std::min(1.0, lineParameter));
            lineParameter2 = std::max(0.0, std::min(1.0, lineParameter2));
            num += (lineParameter2 - lineParameter) * LinearAlgebraUtil::distancePointToPointLongLat(l0, l1);
        }
    }
    value_ = num;
    addToCache();
}
QString StraightLineDistance::valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const {
    return doubleToString(v, format, provider, "{0:n0}");
}

}  // namespace fr::rp
