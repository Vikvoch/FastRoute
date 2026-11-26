#include "core/Route.h"

#include "core/ConvertUtil.h"
#include "core/LinearAlgebraUtil.h"
#include "core/SessionSettings.h"
#include "core/StatisticsUtil.h"

#include <algorithm>
#include <cmath>

namespace fr {

namespace {

using Direction = ParameterizedLocation::Direction;

// C# "waypoint.Attributes[attribute]" (throws if the key is missing).
std::optional<double> attr(const Waypoint& w, WaypointAttribute a) { return w.attributes().at(a); }
std::optional<double> attr(const WaypointPtr& w, WaypointAttribute a) { return w->attributes().at(a); }

// Lifted (nullable) arithmetic like C# double?.
std::optional<double> optSub(const std::optional<double>& a, const std::optional<double>& b) {
    if (a && b) return *a - *b;
    return std::nullopt;
}

// .NET Framework DateTime.AddSeconds/AddMilliseconds round the offset to whole milliseconds (half away from zero).
DateTime netAddMilliseconds(const DateTime& dt, double milliseconds) {
    const auto millis = static_cast<int64_t>(milliseconds + (milliseconds >= 0.0 ? 0.5 : -0.5));
    return dt.addTicks(millis * TimeSpan::TicksPerMillisecond);
}
DateTime netAddSeconds(const DateTime& dt, double seconds) {
    const auto millis = static_cast<int64_t>(seconds * 1000.0 + (seconds >= 0.0 ? 0.5 : -0.5));
    return dt.addTicks(millis * TimeSpan::TicksPerMillisecond);
}

// Math.Ceiling((decimal)a / (decimal)b) for integers, computed exactly.
int64_t ceilDiv(int64_t a, int64_t b) {
    int64_t q = a / b;
    if (a % b != 0 && ((a > 0) == (b > 0))) q++;
    return q;
}

DateTime firstEquallySpacedTime(const DateTime& startTime, const TimeSpan& interval, const DateTime& referenceTime) {
    const int64_t steps = ceilDiv(startTime.ticks() - referenceTime.ticks(), interval.ticks());
    return DateTime(referenceTime.ticks() + steps * interval.ticks(), startTime.kind());
}

DateTime defaultReferenceTime() { return DateTime(2000, 1, 1, 0, 0, 0, 0, DateTimeKind::Utc); }

// Comparer<double?>.Default: null first, then double.CompareTo order (NaN smallest).
bool nullableLess(const std::optional<double>& a, const std::optional<double>& b) {
    if (!a) return b.has_value();
    if (!b) return false;
    const double x = *a;
    const double y = *b;
    if (std::isnan(x)) return !std::isnan(y);
    if (std::isnan(y)) return false;
    return x < y;
}

bool isNotNotReading(const std::optional<MapReadingState>& s) { return !(s && *s == MapReadingState::NotReading); }

}  // namespace

Route::Route(const std::vector<RouteSegmentPtr>& segments)
    : segments_(segments), smoothingIntervals_(SessionSettings::createDefaultSmoothingIntervals()) {}

void Route::setSmoothingIntervals(const SmoothingIntervalMap& v) {
    smoothingIntervals_ = v;
    calculateWaypointAttributes(true);
}

WaypointPtr Route::firstWaypoint() const {
    if (!segments_.empty()) return segments_[0]->waypoints().at(0);
    return nullptr;
}

WaypointPtr Route::lastWaypoint() const {
    if (!segments_.empty()) return segments_.back()->waypoints().at(segments_.back()->waypoints().size() - 1);
    return nullptr;
}

ParameterizedLocation Route::lastPL() const {
    return ParameterizedLocation(static_cast<int>(segments_.size()) - 1, static_cast<double>(segments_.back()->waypoints().size()) - 1);
}

void Route::setLapTimes(const std::vector<DateTime>& v) {
    lapTimes_ = v;
    std::stable_sort(lapTimes_.begin(), lapTimes_.end());
}

void Route::initialize() { calculateWaypointAttributes(true); }

void Route::ensureUtcTimes() {
    for (const auto& segment : segments_)
        for (const auto& waypoint : segment->waypoints()) waypoint->setTime(waypoint->time().toUniversalTime());
}

LongLat Route::centerLongLat() const {
    const RectangleD rect = boundingRectangle();
    return LongLat(rect.center().x, rect.center().y);
}

RectangleD Route::boundingProjectedRectangle(const LongLat& projectionOrigin) const {
    double minX = 0.0, minY = 0.0, maxX = 0.0, maxY = 0.0;
    for (size_t i = 0; i < segments_.size(); i++) {
        const auto& waypoints = segments_[i]->waypoints();
        for (size_t j = 0; j < waypoints.size(); j++) {
            const PointD p = waypoints[j]->longLat().project(projectionOrigin);
            const bool first = (i == 0 && j == 0);
            if (p.x < minX || first) minX = p.x;
            if (p.y < minY || first) minY = p.y;
            if (p.x > maxX || first) maxX = p.x;
            if (p.y > maxY || first) maxY = p.y;
        }
    }
    return RectangleD(PointD(minX, minY), SizeD(maxX - minX, maxY - minY));
}

RectangleD Route::boundingRectangle() const {
    double minLon = 0.0, minLat = 0.0, maxLon = 0.0, maxLat = 0.0;
    for (size_t i = 0; i < segments_.size(); i++) {
        const auto& waypoints = segments_[i]->waypoints();
        for (size_t j = 0; j < waypoints.size(); j++) {
            const LongLat& ll = waypoints[j]->longLat();
            const bool first = (i == 0 && j == 0);
            if (ll.longitude() < minLon || first) minLon = ll.longitude();
            if (ll.latitude() < minLat || first) minLat = ll.latitude();
            if (ll.longitude() > maxLon || first) maxLon = ll.longitude();
            if (ll.latitude() > maxLat || first) maxLat = ll.latitude();
        }
    }
    return RectangleD(PointD(minLon, minLat), SizeD(maxLon - minLon, maxLat - minLat));
}

PointD Route::getProjectedLocationFromParameterizedLocation(const ParameterizedLocation& pl, const LongLat& projectionOrigin) const {
    const auto& waypoints = segments_.at(static_cast<size_t>(pl.segmentIndex()))->waypoints();
    if (pl.isNode()) return waypoints.at(static_cast<size_t>(pl.value()))->longLat().project(projectionOrigin);
    int index = static_cast<int>(pl.floor().value());
    if (index >= static_cast<int>(waypoints.size()) - 1) index = static_cast<int>(waypoints.size()) - 2;
    if (waypoints.size() < 2) return waypoints.at(0)->longLat().project(projectionOrigin);
    const double t = pl.value() - index;
    const PointD p0 = waypoints[index]->longLat().project(projectionOrigin);
    const PointD p1 = waypoints[index + 1]->longLat().project(projectionOrigin);
    return PointD(p0.x + t * (p1.x - p0.x), p0.y + t * (p1.y - p0.y));
}

LongLat Route::getLocationFromParameterizedLocation(const ParameterizedLocation& pl) const {
    const auto& waypoints = segments_.at(static_cast<size_t>(pl.segmentIndex()))->waypoints();
    if (pl.isNode()) return waypoints.at(static_cast<size_t>(pl.value()))->longLat();
    int index = static_cast<int>(pl.floor().value());
    if (index >= static_cast<int>(waypoints.size()) - 1) index = static_cast<int>(waypoints.size()) - 2;
    if (waypoints.size() < 2) return waypoints.at(0)->longLat();
    const double t = pl.value() - index;
    const LongLat& l0 = waypoints[index]->longLat();
    const LongLat& l1 = waypoints[index + 1]->longLat();
    return LongLat(l0.longitude() + t * (l1.longitude() - l0.longitude()), l0.latitude() + t * (l1.latitude() - l0.latitude()));
}

DateTime Route::getTimeFromParameterizedLocation(const ParameterizedLocation& pl) const {
    const auto& waypoints = segments_.at(static_cast<size_t>(pl.segmentIndex()))->waypoints();
    if (pl.isNode()) return waypoints.at(static_cast<size_t>(pl.value()))->time();
    int index = static_cast<int>(pl.floor().value());
    if (index >= static_cast<int>(waypoints.size()) - 1) index = static_cast<int>(waypoints.size()) - 2;
    if (waypoints.size() < 2) return waypoints.at(0)->time();
    const double t = pl.value() - index;
    const DateTime& t0 = waypoints[index]->time();
    const DateTime& t1 = waypoints[index + 1]->time();
    return DateTime(t0.ticks() + static_cast<int64_t>(t * static_cast<double>(t1.ticks() - t0.ticks())), t0.kind());
}

std::optional<double> Route::getOriginalAttributeFromParameterizedLocation(WaypointAttribute attribute, const ParameterizedLocation& pl) const {
    if (attribute != WaypointAttribute::HeartRate && attribute != WaypointAttribute::Altitude)
        throw Exception(QStringLiteral("The 'attribute' parameter must be either WaypointAttribute.HeartRate or WaypointAttribute.Altitude"));
    const auto& waypoints = segments_.at(static_cast<size_t>(pl.segmentIndex()))->waypoints();
    if (pl.isNode()) return waypoints.at(static_cast<size_t>(pl.value()))->getOriginalAttribute(attribute);
    int index = static_cast<int>(pl.floor().value());
    if (index >= static_cast<int>(waypoints.size()) - 1) index = static_cast<int>(waypoints.size()) - 2;
    if (waypoints.size() < 2) return waypoints.at(0)->getOriginalAttribute(attribute);
    const double t = pl.value() - index;
    const std::optional<double> a0 = waypoints[index]->getOriginalAttribute(attribute);
    const std::optional<double> a1 = waypoints[index + 1]->getOriginalAttribute(attribute);
    if (a0 && a1) return *a0 + t * (*a1 - *a0);
    return std::nullopt;
}

std::optional<double> Route::getAttributeFromParameterizedLocation(WaypointAttribute attribute, const ParameterizedLocation& pl) const {
    const auto& waypoints = segments_.at(static_cast<size_t>(pl.segmentIndex()))->waypoints();
    if (pl.isNode()) {
        const auto& attributes = waypoints.at(static_cast<size_t>(pl.value()))->attributes();
        auto it = attributes.find(attribute);
        if (it == attributes.end()) return std::nullopt;
        return it->second;
    }
    int index = static_cast<int>(pl.floor().value());
    if (index >= static_cast<int>(waypoints.size()) - 1) index = static_cast<int>(waypoints.size()) - 2;
    if (waypoints.size() < 2) return attr(waypoints.at(0), attribute);
    const double t = pl.value() - index;
    return getAttributeValueBetweenWaypoints(*waypoints[index], *waypoints[index + 1], t, attribute);
}

OptPL Route::getParameterizedLocationFromTime(const DateTime& time) const { return getParameterizedLocationFromTime(time, false); }

OptPL Route::getParameterizedLocationFromTime(const DateTime& time, bool strict) const {
    if (time <= firstWaypoint()->time()) return firstPL();
    if (time >= lastWaypoint()->time()) return lastPL();
    for (int i = 0; i < static_cast<int>(segments_.size()); i++) {
        const RouteSegment& segment = *segments_[i];
        const auto& waypoints = segment.waypoints();
        if (strict && (time < segment.firstWaypoint()->time() || time > segment.lastWaypoint()->time())) continue;
        if (time <= segment.firstWaypoint()->time()) return ParameterizedLocation(i, 0.0);
        if (!(time <= segment.lastWaypoint()->time())) continue;
        // Binary search for the waypoint interval containing the time.
        int low = 0;
        int high = static_cast<int>(waypoints.size()) - 2;
        while (high >= low) {
            const int mid = (low + high) / 2;
            if (time < waypoints[mid]->time()) {
                high = mid - 1;
                continue;
            }
            if (time > waypoints[mid + 1]->time()) {
                low = mid + 1;
                continue;
            }
            const int64_t duration = waypoints[mid + 1]->time().ticks() - waypoints[mid]->time().ticks();
            if (duration == 0) return ParameterizedLocation(i, mid);
            return ParameterizedLocation(i, static_cast<double>(mid) + static_cast<double>(time.ticks() - waypoints[mid]->time().ticks()) /
                                                                           static_cast<double>(duration));
        }
    }
    return std::nullopt;
}

OptPL Route::getParameterizedLocationFromTime(const DateTime& time, const OptPL& initialGuess, Direction direction) const {
    if (time <= firstWaypoint()->time()) return firstPL();
    if (time >= lastWaypoint()->time()) return lastPL();
    if (!initialGuess) return getParameterizedLocationFromTime(time);
    ParameterizedLocation pl = initialGuess->floor();
    if (direction == Direction::Forward) {
        const ParameterizedLocation last = lastPL();
        while (pl < last) {
            const ParameterizedLocation nextNode(pl.segmentIndex(), static_cast<int>(pl.value()) + 1);
            if (!isLastPLInSegment(nextNode)) {
                const Waypoint& w0 = *segments_[pl.segmentIndex()]->waypoints()[static_cast<size_t>(pl.value())];
                const Waypoint& w1 = *segments_[nextNode.segmentIndex()]->waypoints()[static_cast<size_t>(nextNode.value())];
                if (time >= w0.time() && time <= w1.time()) {
                    if (w1.time().ticks() == w0.time().ticks()) return ParameterizedLocation(pl.segmentIndex(), static_cast<int>(pl.value()));
                    return ParameterizedLocation(pl.segmentIndex(),
                                                 static_cast<double>(static_cast<int>(pl.value())) +
                                                     static_cast<double>(time.ticks() - w0.time().ticks()) /
                                                         static_cast<double>(w1.time().ticks() - w0.time().ticks()));
                }
            }
            const OptPL next = getNextPLNode(pl, Direction::Forward);
            if (!next) break;  // FastRoute: the original would throw a NullReferenceException here
            pl = *next;
        }
    } else {
        const ParameterizedLocation first = firstPL();
        while (pl > first) {
            const ParameterizedLocation nextNode(pl.segmentIndex(), static_cast<int>(pl.value()) + 1);
            if (!isLastPLInSegment(nextNode)) {
                const Waypoint& w0 = *segments_[pl.segmentIndex()]->waypoints()[static_cast<size_t>(pl.value())];
                const Waypoint& w1 = *segments_[nextNode.segmentIndex()]->waypoints()[static_cast<size_t>(nextNode.value())];
                if (time >= w0.time() && time <= w1.time())
                    return ParameterizedLocation(pl.segmentIndex(), static_cast<double>(static_cast<int>(pl.value())) +
                                                                        static_cast<double>(time.ticks() - w0.time().ticks()) /
                                                                            static_cast<double>(w1.time().ticks() - w0.time().ticks()));
            }
            const OptPL next = getNextPLNode(pl, Direction::Backward);
            if (!next) break;
            pl = *next;
        }
    }
    return getParameterizedLocationFromTime(time);
}

OptPL Route::getParameterizedLocationFromDistance(double distance) const {
    if (distance <= attr(firstWaypoint(), WaypointAttribute::Distance).value()) return firstPL();
    if (distance >= attr(lastWaypoint(), WaypointAttribute::Distance).value()) return lastPL();
    for (int i = 0; i < static_cast<int>(segments_.size()); i++) {
        const auto& waypoints = segments_[i]->waypoints();
        for (int j = 0; j < static_cast<int>(waypoints.size()) - 1; j++) {
            const double d0 = attr(waypoints[j], WaypointAttribute::Distance).value();
            const double d1 = attr(waypoints[j + 1], WaypointAttribute::Distance).value();
            if (distance >= d0 && distance <= d1) return ParameterizedLocation(i, static_cast<double>(j) + (distance - d0) / (d1 - d0));
            if (distance < d0) return ParameterizedLocation(i, j);
        }
    }
    return std::nullopt;
}

std::vector<ParameterizedLocation> Route::getEquallySpacedParameterizedLocations(const DateTime& startTime, const DateTime& endTime,
                                                                                 const TimeSpan& interval) const {
    return getEquallySpacedParameterizedLocations(startTime, endTime, interval, defaultReferenceTime());
}

std::vector<ParameterizedLocation> Route::getEquallySpacedParameterizedLocations(const DateTime& startTime, const DateTime& endTime,
                                                                                 const TimeSpan& interval, const DateTime& referenceTime) const {
    DateTime time = firstEquallySpacedTime(startTime, interval, referenceTime);
    std::vector<ParameterizedLocation> list;
    OptPL pl = getParameterizedLocationFromTime(time);
    while (time <= endTime) {
        list.push_back(pl.value());
        time += interval;
        pl = getParameterizedLocationFromTime(time, pl, Direction::Forward);
    }
    return list;
}

std::vector<DateTime> Route::getEquallySpacedTimes(const DateTime& startTime, const DateTime& endTime, const TimeSpan& interval) const {
    return getEquallySpacedTimes(startTime, endTime, interval, defaultReferenceTime());
}

std::vector<DateTime> Route::getEquallySpacedTimes(const DateTime& startTime, const DateTime& endTime, const TimeSpan& interval,
                                                   const DateTime& referenceTime) const {
    std::vector<DateTime> list;
    for (DateTime time = firstEquallySpacedTime(startTime, interval, referenceTime); time <= endTime; time += interval) list.push_back(time);
    return list;
}

std::vector<WaypointPtr> Route::getEquallySpacedWaypoints(const DateTime& startTime, const DateTime& endTime, const TimeSpan& interval,
                                                          const DateTime& referenceTime) const {
    DateTime time = firstEquallySpacedTime(startTime, interval, referenceTime);
    const std::vector<ParameterizedLocation> pls = getEquallySpacedParameterizedLocations(startTime, endTime, interval, referenceTime);
    std::vector<WaypointPtr> list;
    for (const auto& pl : pls) {
        WaypointPtr waypoint = createWaypointFromParameterizedLocation(pl);
        waypoint->setTime(time);
        list.push_back(waypoint);
        time += interval;
    }
    return list;
}

std::vector<WaypointPtr> Route::getEquallySpacedWaypoints(const DateTime& startTime, const DateTime& endTime, const TimeSpan& interval) const {
    return getEquallySpacedWaypoints(startTime, endTime, interval, defaultReferenceTime());
}

void Route::calculateWaypointAttributes(bool routeChanged) {
    if (suppressWaypointAttributeCalculation_) return;
    if (routeChanged) {
        double distance = 0.0;
        double elapsedTime = 0.0;
        for (const auto& segment : segments_) {
            const auto& waypoints = segment->waypoints();
            for (size_t j = 0; j < waypoints.size(); j++) {
                Waypoint& waypoint = *waypoints[j];
                double distanceIncrement = 0.0;
                double timeIncrement = 0.0;
                waypoint.attributes()[WaypointAttribute::Longitude] = waypoint.longLat().longitude();
                waypoint.attributes()[WaypointAttribute::Latitude] = waypoint.longLat().latitude();
                if (j > 0) {
                    distanceIncrement = LinearAlgebraUtil::distancePointToPointLongLat(waypoint.longLat(), waypoints[j - 1]->longLat());
                    timeIncrement = waypoint.time().subtract(waypoints[j - 1]->time()).totalSeconds();
                }
                elapsedTime += timeIncrement;
                distance += distanceIncrement;
                waypoint.attributes()[WaypointAttribute::Distance] = distance;
                waypoint.attributes()[WaypointAttribute::ElapsedTime] = elapsedTime;
            }
        }
        waypointAttributeExists_.clear();
        for (WaypointAttribute a : {WaypointAttribute::HeartRate, WaypointAttribute::Altitude, WaypointAttribute::MapReadingDuration})
            waypointAttributeExists_[a] = checkIfWaypointAttributeExists(a);
        calculateSpeeds();
        calculateSlidingAverageAttributes(WaypointAttribute::HeartRate, smoothingIntervals_.at(WaypointAttribute::HeartRate));
        calculateSlidingAverageAttributes(WaypointAttribute::Altitude, smoothingIntervals_.at(WaypointAttribute::Altitude));
        calculateInclinations();
        calculateMapReadings();
    }
    calculateDirectionDeviationsToNextLap();
}

WaypointPtr Route::createWaypointFromParameterizedLocation(const ParameterizedLocation& pl) const {
    auto waypoint = std::make_shared<Waypoint>();
    const auto& waypoints = segments_.at(static_cast<size_t>(pl.segmentIndex()))->waypoints();
    int index = static_cast<int>(pl.floor().value());
    if (index >= static_cast<int>(waypoints.size()) - 1) index = static_cast<int>(waypoints.size()) - 2;
    if (waypoints.size() < 2) return waypoints.at(0);
    const Waypoint& w0 = *waypoints[index];
    const Waypoint& w1 = *waypoints[index + 1];
    const double t = pl.value() - index;
    waypoint->setTime(DateTime(w0.time().ticks() + static_cast<int64_t>(t * static_cast<double>(w1.time().ticks() - w0.time().ticks())),
                               w0.time().kind()));
    waypoint->setLongLat(LongLat(w0.longLat().longitude() + t * (w1.longLat().longitude() - w0.longLat().longitude()),
                                 w0.longLat().latitude() + t * (w1.longLat().latitude() - w0.longLat().latitude())));
    if (w0.altitude() && w1.altitude()) waypoint->setAltitude(*w0.altitude() + t * (*w1.altitude() - *w0.altitude()));
    if (w0.heartRate() && w1.heartRate()) waypoint->setHeartRate(*w0.heartRate() + t * (*w1.heartRate() - *w0.heartRate()));

    std::vector<WaypointAttribute> attributes{WaypointAttribute::Pace,      WaypointAttribute::HeartRate,
                                              WaypointAttribute::Altitude,  WaypointAttribute::Speed,
                                              WaypointAttribute::DirectionDeviationToNextLap,
                                              WaypointAttribute::ElapsedTime, WaypointAttribute::Distance,
                                              WaypointAttribute::Inclination, WaypointAttribute::Direction,
                                              WaypointAttribute::Longitude, WaypointAttribute::Latitude};
    if (waypointAttributeExists_.at(WaypointAttribute::MapReadingDuration)) {
        if (pl.isNode()) {
            waypoint->setMapReadingState(w0.mapReadingState());
        } else {
            const bool reading = isNotNotReading(w0.mapReadingState()) && isNotNotReading(w1.mapReadingState());
            waypoint->setMapReadingState(reading ? MapReadingState::Reading : MapReadingState::NotReading);
        }
        attributes.insert(attributes.end(), {WaypointAttribute::MapReadingDuration, WaypointAttribute::MapReadingState,
                                             WaypointAttribute::PreviousMapReadingEnd, WaypointAttribute::NextMapReadingStart});
    }
    for (WaypointAttribute a : attributes) waypoint->attributes()[a] = getAttributeValueBetweenWaypoints(w0, w1, t, a);
    return waypoint;
}

WaypointPtr Route::createWaypointFromTime(const DateTime& time) const {
    return createWaypointFromParameterizedLocation(getParameterizedLocationFromTime(time).value());
}

Route::CutRouteDataPtr Route::cut(const ParameterizedLocation& pl, CutType cutType) {
    auto data = std::make_shared<CutRouteData>();
    data->setCutType(cutType);
    const int segmentIndex = pl.segmentIndex();
    switch (cutType) {
        case CutType::Before: {
            data->segments().insert(data->segments().end(), segments_.begin(), segments_.begin() + segmentIndex);
            if (!pl.isNode()) {
                WaypointPtr insertedWaypoint = createWaypointFromParameterizedLocation(pl);
                auto removedPart = std::make_shared<RouteSegment>();
                segments_.erase(segments_.begin(), segments_.begin() + segmentIndex);
                auto& waypoints = segments_[0]->waypoints();
                const int count = static_cast<int>(pl.ceiling().value());
                removedPart->waypoints().insert(removedPart->waypoints().end(), waypoints.begin(), waypoints.begin() + count);
                data->segments().push_back(removedPart);
                waypoints.erase(waypoints.begin(), waypoints.begin() + count);
                waypoints.insert(waypoints.begin(), insertedWaypoint);
                data->setWaypointInsertedAtCut(insertedWaypoint);
            } else {
                auto removedPart = std::make_shared<RouteSegment>();
                segments_.erase(segments_.begin(), segments_.begin() + segmentIndex);
                auto& waypoints = segments_[0]->waypoints();
                const int count = static_cast<int>(pl.value());
                removedPart->waypoints().insert(removedPart->waypoints().end(), waypoints.begin(), waypoints.begin() + count);
                data->segments().push_back(removedPart);
                waypoints.erase(waypoints.begin(), waypoints.begin() + count);
            }
            const WaypointPtr first = segments_[0]->firstWaypoint();
            if (waypointAttributeExists_.at(WaypointAttribute::MapReadingDuration) && first->mapReadingState() == MapReadingState::Reading)
                first->setMapReadingState(MapReadingState::StartReading);
            break;
        }
        case CutType::After: {
            const int segmentCount = static_cast<int>(segments_.size());
            if (segmentIndex < segmentCount - 1) {
                data->segments().insert(data->segments().end(), segments_.begin() + segmentIndex + 1, segments_.end());
                segments_.erase(segments_.begin() + segmentIndex + 1, segments_.end());
            }
            const int ceilingIndex = static_cast<int>(pl.ceiling().value());
            auto& waypoints = segments_[segmentIndex]->waypoints();
            const int count = static_cast<int>(waypoints.size());
            if (!pl.isNode()) {
                WaypointPtr insertedWaypoint = createWaypointFromParameterizedLocation(pl);
                auto removedPart = std::make_shared<RouteSegment>();
                removedPart->waypoints().insert(removedPart->waypoints().end(), waypoints.begin() + ceilingIndex, waypoints.begin() + count);
                data->segments().insert(data->segments().begin(), removedPart);
                waypoints.erase(waypoints.begin() + ceilingIndex, waypoints.begin() + count);
                waypoints.insert(waypoints.begin() + ceilingIndex, insertedWaypoint);
                data->setWaypointInsertedAtCut(insertedWaypoint);
            } else {
                auto removedPart = std::make_shared<RouteSegment>();
                removedPart->waypoints().insert(removedPart->waypoints().end(), waypoints.begin() + ceilingIndex + 1, waypoints.begin() + count);
                data->segments().insert(data->segments().begin(), removedPart);
                waypoints.erase(waypoints.begin() + ceilingIndex + 1, waypoints.begin() + count);
            }
            const WaypointPtr last = segments_.back()->lastWaypoint();
            if (waypointAttributeExists_.at(WaypointAttribute::MapReadingDuration) && last->mapReadingState() == MapReadingState::Reading)
                last->setMapReadingState(MapReadingState::EndReading);
            break;
        }
    }
    return data;
}

void Route::unCut(const CutRouteData& data) {
    const auto& cutSegments = data.segments();
    const int cutCount = static_cast<int>(cutSegments.size());
    switch (data.cutType()) {
        case CutType::Before: {
            const WaypointPtr firstRemaining = segments_[0]->firstWaypoint();
            const WaypointPtr lastCut = cutSegments[cutCount - 1]->lastWaypoint();
            if (data.waypointInsertedAtCut()) {
                auto& waypoints = segments_[0]->waypoints();
                auto it = std::find(waypoints.begin(), waypoints.end(), data.waypointInsertedAtCut());
                if (it != waypoints.end()) waypoints.erase(it);
            }
            segments_.insert(segments_.begin(), cutSegments.begin(), cutSegments.begin() + (cutCount - 1));
            auto& target = segments_[cutCount - 1]->waypoints();
            const auto& source = cutSegments[cutCount - 1]->waypoints();
            target.insert(target.begin(), source.begin(), source.end());
            if (!data.waypointInsertedAtCut()) {
                // FastRoute: null check on lastCut (the original would throw if the cut part was empty).
                if (firstRemaining->mapReadingState() == MapReadingState::StartReading && lastCut &&
                    (lastCut->mapReadingState() == MapReadingState::Reading || lastCut->mapReadingState() == MapReadingState::StartReading))
                    firstRemaining->setMapReadingState(MapReadingState::Reading);
            }
            break;
        }
        case CutType::After: {
            const WaypointPtr lastRemaining = segments_.back()->lastWaypoint();
            const WaypointPtr firstCut = cutSegments[0]->firstWaypoint();
            auto& waypoints = segments_.back()->waypoints();
            if (data.waypointInsertedAtCut()) {
                auto it = std::find(waypoints.begin(), waypoints.end(), data.waypointInsertedAtCut());
                if (it != waypoints.end()) waypoints.erase(it);
            }
            const auto& source = cutSegments[0]->waypoints();
            waypoints.insert(waypoints.end(), source.begin(), source.end());
            segments_.insert(segments_.end(), cutSegments.begin() + 1, cutSegments.end());
            if (!data.waypointInsertedAtCut()) {
                // FastRoute: null check on firstCut (the original would throw if the cut part was empty).
                if (lastRemaining->mapReadingState() == MapReadingState::EndReading && firstCut &&
                    (firstCut->mapReadingState() == MapReadingState::Reading || firstCut->mapReadingState() == MapReadingState::EndReading))
                    lastRemaining->setMapReadingState(MapReadingState::Reading);
            }
            break;
        }
    }
}

std::vector<std::optional<double>> Route::getMomentaneousValueList(WaypointAttribute attribute, const ParameterizedLocation& startPL,
                                                                   const ParameterizedLocation& endPL, const TimeSpan& samplingInterval) const {
    DateTime time = getTimeFromParameterizedLocation(startPL);
    const DateTime endTime = getTimeFromParameterizedLocation(endPL);
    ParameterizedLocation previousPL = getParameterizedLocationOfPreviousWaypoint(startPL, false);
    ParameterizedLocation nextPL = getParameterizedLocationOfNextWaypoint(startPL, true);
    WaypointPtr previousWaypoint = getClosestWaypointFromParameterizedLocation(previousPL);
    WaypointPtr nextWaypoint = getClosestWaypointFromParameterizedLocation(nextPL);
    std::vector<std::optional<double>> list;
    while (time < endTime) {
        const double secondsSincePrevious = time.subtract(previousWaypoint->time()).totalSeconds();
        const double secondsBetween = nextWaypoint->time().subtract(previousWaypoint->time()).totalSeconds();
        const double t = (secondsBetween > 0.0) ? (secondsSincePrevious / secondsBetween) : 0.0;
        list.push_back(getAttributeValueBetweenWaypoints(*previousWaypoint, *nextWaypoint, 1.0 - t, attribute));
        DateTime nextTime = time.add(samplingInterval);
        while (nextWaypoint->time() <= nextTime && nextTime < endTime) {
            previousPL = nextPL;
            nextPL = getParameterizedLocationOfNextWaypoint(nextPL, true);
            if (previousPL.segmentIndex() != nextPL.segmentIndex()) {
                previousPL = nextPL;
                nextPL = getParameterizedLocationOfNextWaypoint(nextPL, true);
                previousWaypoint = getClosestWaypointFromParameterizedLocation(previousPL);
                nextWaypoint = getClosestWaypointFromParameterizedLocation(nextPL);
                nextTime = previousWaypoint->time();
            } else {
                previousWaypoint = nextWaypoint;
                nextWaypoint = getClosestWaypointFromParameterizedLocation(nextPL);
            }
        }
        time = nextTime;
    }
    return list;
}

std::optional<double> Route::getOrderedValue(WaypointAttribute attribute, double percentage, const TimeSpan& samplingInterval) const {
    auto values = getMomentaneousValueList(attribute, getParameterizedLocationFromTime(firstWaypoint()->time()).value(),
                                           getParameterizedLocationFromTime(lastWaypoint()->time()).value(), samplingInterval);
    std::sort(values.begin(), values.end(), nullableLess);
    const int index = static_cast<int>(percentage * static_cast<double>(values.size()));
    return values.at(static_cast<size_t>(std::min(index, static_cast<int>(values.size()) - 1)));
}

std::vector<std::optional<double>> Route::getOrderedValues(WaypointAttribute attribute, const std::vector<double>& percentages,
                                                           const TimeSpan& samplingInterval) const {
    auto values = getMomentaneousValueList(attribute, getParameterizedLocationFromTime(firstWaypoint()->time()).value(),
                                           getParameterizedLocationFromTime(lastWaypoint()->time()).value(), samplingInterval);
    std::sort(values.begin(), values.end(), nullableLess);
    std::vector<std::optional<double>> list;
    for (double percentage : percentages) {
        const int index = static_cast<int>(percentage * static_cast<double>(values.size()));
        const int clamped = std::min(index, static_cast<int>(values.size()) - 1);
        if (clamped >= 0) list.push_back(values[static_cast<size_t>(clamped)]);
    }
    return list;
}

double Route::calculatePaceStandardDeviation(const ParameterizedLocation& start, const ParameterizedLocation& end) const {
    return calculatePaceStandardDeviation(start, end, Interval(0.0, 0.0));
}

std::vector<std::pair<ParameterizedLocation, WaypointPtr>> Route::collectWaypointsBetween(const ParameterizedLocation& start,
                                                                                          const ParameterizedLocation& end) const {
    std::vector<std::pair<ParameterizedLocation, WaypointPtr>> list;
    const ParameterizedLocation next = getParameterizedLocationOfNextWaypoint(start, false);
    const ParameterizedLocation previous = getParameterizedLocationOfPreviousWaypoint(end, false);
    OptPL pl = next;
    if (!start.isNode()) list.emplace_back(start, createWaypointFromParameterizedLocation(start));
    while (pl && *pl <= previous) {
        if (pl->value() > static_cast<double>(segments_[pl->segmentIndex()]->waypoints().size()) - 1) {
            pl->setSegmentIndex(pl->segmentIndex() + 1);
            pl->setValue(0.0);
        }
        list.emplace_back(*pl, getClosestWaypointFromParameterizedLocation(*pl));
        pl = getNextPLNode(*pl, Direction::Forward);
    }
    if (!end.isNode()) list.emplace_back(end, createWaypointFromParameterizedLocation(end));
    return list;
}

double Route::calculatePaceStandardDeviation(const ParameterizedLocation& start, const ParameterizedLocation& end,
                                             const Interval& slidingAverageInterval) const {
    const auto list = collectWaypointsBetween(start, end);
    const int n = static_cast<int>(list.size());
    std::vector<StatisticsUtil::WeightedItem> items;
    // Weight: half the time to the previous and next item (within the same segment).
    auto weight = [&](int i) {
        const ParameterizedLocation& pl = list[i].first;
        const Waypoint& w = *list[i].second;
        const double before =
            (i == 0 || isFirstPLInSegment(pl)) ? 0.0 : (static_cast<double>(w.time().ticks() - list[i - 1].second->time().ticks()) / 10000000.0 / 2.0);
        const double after = (i == n - 1 || isLastPLInSegment(pl))
                                 ? 0.0
                                 : (static_cast<double>(list[i + 1].second->time().ticks() - w.time().ticks()) / 10000000.0 / 2.0);
        return before + after;
    };
    if (slidingAverageInterval.length() == 0.0) {
        for (int i = 0; i < n; i++) {
            const ParameterizedLocation& pl = list[i].first;
            const double speed =
                attr(segments_[pl.segmentIndex()]->waypoints()[static_cast<size_t>(pl.value())], WaypointAttribute::Speed).value();
            items.emplace_back(weight(i), ConvertUtil::toPace(speed).totalSeconds());
        }
    } else {
        OptPL windowStart = getParameterizedLocationFromTime(netAddSeconds(list.at(0).second->time(), slidingAverageInterval.start()));
        OptPL windowEnd = getParameterizedLocationFromTime(netAddSeconds(list.at(0).second->time(), slidingAverageInterval.end()));
        for (int j = 0; j < n; j++) {
            windowStart = getParameterizedLocationFromTime(netAddSeconds(list[j].second->time(), slidingAverageInterval.start()), windowStart,
                                                           Direction::Forward);
            windowEnd = getParameterizedLocationFromTime(netAddSeconds(list[j].second->time(), slidingAverageInterval.end()), windowEnd,
                                                         Direction::Forward);
            if (!windowStart || !windowEnd) continue;
            const int segmentIndex = list[j].first.segmentIndex();
            if (windowStart->segmentIndex() < segmentIndex) windowStart = ParameterizedLocation(segmentIndex, 0.0);
            if (windowEnd->segmentIndex() > segmentIndex)
                windowEnd = ParameterizedLocation(segmentIndex, static_cast<double>(segments_[segmentIndex]->waypoints().size()) - 1);
            const Waypoint& w = *list[j].second;
            const double pace = ConvertUtil::toPace(attr(w, WaypointAttribute::Speed).value()).totalSeconds();
            const double startDistance = getAttributeFromParameterizedLocation(WaypointAttribute::Distance, *windowStart).value();
            const double endDistance = getAttributeFromParameterizedLocation(WaypointAttribute::Distance, *windowEnd).value();
            const double seconds = getTimeFromParameterizedLocation(*windowEnd).subtract(getTimeFromParameterizedLocation(*windowStart)).totalSeconds();
            const double averageSpeed = (seconds == 0.0) ? 0.0 : ((endDistance - startDistance) / seconds);
            const double averagePace = ConvertUtil::toPace(averageSpeed).totalSeconds();
            items.emplace_back(weight(j), pace - averagePace);
        }
    }
    return StatisticsUtil::getStandardDeviation(items);
}

double Route::calculateSpeedPercentualStandardDeviation(const ParameterizedLocation& start, const ParameterizedLocation& end) const {
    return calculateSpeedPercentualStandardDeviation(start, end, Interval(0.0, 0.0));
}

double Route::calculateSpeedPercentualStandardDeviation(const ParameterizedLocation& start, const ParameterizedLocation& end,
                                                        const Interval& slidingAverageInterval) const {
    const auto list = collectWaypointsBetween(start, end);
    const int n = static_cast<int>(list.size());
    std::vector<StatisticsUtil::WeightedItem> items;
    auto weight = [&](int i) {
        const ParameterizedLocation& pl = list[i].first;
        const Waypoint& w = *list[i].second;
        const double before =
            (i == 0 || isFirstPLInSegment(pl)) ? 0.0 : (static_cast<double>(w.time().ticks() - list[i - 1].second->time().ticks()) / 10000000.0 / 2.0);
        const double after = (i == n - 1 || isLastPLInSegment(pl))
                                 ? 0.0
                                 : (static_cast<double>(list[i + 1].second->time().ticks() - w.time().ticks()) / 10000000.0 / 2.0);
        return before + after;
    };
    if (slidingAverageInterval.length() == 0.0) {
        const double totalElapsedTime = getAttributeFromParameterizedLocation(WaypointAttribute::ElapsedTime, lastPL()).value();
        const double averageSpeed = (getAttributeFromParameterizedLocation(WaypointAttribute::Distance, lastPL()).value() -
                                     getAttributeFromParameterizedLocation(WaypointAttribute::Distance, firstPL()).value()) /
                                    ((totalElapsedTime == 0.0) ? 0.0 : totalElapsedTime);
        for (int i = 0; i < n; i++) {
            const ParameterizedLocation& pl = list[i].first;
            const double speed =
                attr(segments_[pl.segmentIndex()]->waypoints()[static_cast<size_t>(pl.value())], WaypointAttribute::Speed).value();
            items.emplace_back(weight(i), (averageSpeed == 0.0) ? 0.0 : (speed / averageSpeed));
        }
    } else {
        OptPL windowStart = getParameterizedLocationFromTime(netAddSeconds(list.at(0).second->time(), slidingAverageInterval.start()));
        OptPL windowEnd = getParameterizedLocationFromTime(netAddSeconds(list.at(0).second->time(), slidingAverageInterval.end()));
        for (int j = 0; j < n; j++) {
            windowStart = getParameterizedLocationFromTime(netAddSeconds(list[j].second->time(), slidingAverageInterval.start()), windowStart,
                                                           Direction::Forward);
            windowEnd = getParameterizedLocationFromTime(netAddSeconds(list[j].second->time(), slidingAverageInterval.end()), windowEnd,
                                                         Direction::Forward);
            if (!windowStart || !windowEnd) continue;
            const int segmentIndex = list[j].first.segmentIndex();
            if (windowStart->segmentIndex() < segmentIndex) windowStart = ParameterizedLocation(segmentIndex, 0.0);
            if (windowEnd->segmentIndex() > segmentIndex)
                windowEnd = ParameterizedLocation(segmentIndex, static_cast<double>(segments_[segmentIndex]->waypoints().size()) - 1);
            const Waypoint& w = *list[j].second;
            const double startDistance = getAttributeFromParameterizedLocation(WaypointAttribute::Distance, *windowStart).value();
            const double endDistance = getAttributeFromParameterizedLocation(WaypointAttribute::Distance, *windowEnd).value();
            const double seconds = getTimeFromParameterizedLocation(*windowEnd).subtract(getTimeFromParameterizedLocation(*windowStart)).totalSeconds();
            const double averageSpeed = (seconds == 0.0) ? 0.0 : ((endDistance - startDistance) / seconds);
            items.emplace_back(weight(j), (averageSpeed == 0.0) ? 0.0 : (attr(w, WaypointAttribute::Speed).value() / averageSpeed));
        }
    }
    return StatisticsUtil::getStandardDeviation(items);
}

double Route::calculateAverageDirectionDeviationToNextLap(const ParameterizedLocation& start, const ParameterizedLocation& end) const {
    const ParameterizedLocation next = getParameterizedLocationOfNextWaypoint(start, false);
    const ParameterizedLocation previous = getParameterizedLocationOfPreviousWaypoint(end, false);
    DateTime previousTime = getTimeFromParameterizedLocation(start);
    OptPL pl = next;
    double weightedSum = 0.0;
    double totalTicks = 0.0;
    while (pl && *pl <= previous) {
        if (pl->value() > static_cast<double>(segments_[pl->segmentIndex()]->waypoints().size()) - 1) {
            pl->setSegmentIndex(pl->segmentIndex() + 1);
            pl->setValue(0.0);
            previousTime = getTimeFromParameterizedLocation(*pl);
        }
        const DateTime time = getTimeFromParameterizedLocation(*pl);
        const int64_t ticks = time.ticks() - previousTime.ticks();
        weightedSum += static_cast<double>(ticks) *
                       getAttributeFromParameterizedLocation(WaypointAttribute::DirectionDeviationToNextLap, *pl).value();
        totalTicks += static_cast<double>(ticks);
        previousTime = time;
        pl = getNextPLNode(*pl, Direction::Forward);
    }
    if (totalTicks != 0.0) return weightedSum / totalTicks;
    return 0.0;
}

bool Route::containsWaypointAttribute(WaypointAttribute attribute) const { return waypointAttributeExists_.at(attribute); }

std::optional<std::vector<DateTime>> Route::getMapReadingsList() const {
    if (!waypointAttributeExists_.at(WaypointAttribute::MapReadingDuration)) return std::nullopt;
    std::vector<DateTime> list;
    for (const auto& segment : segments_)
        for (const auto& waypoint : segment->waypoints())
            if (waypoint->mapReadingState() == MapReadingState::StartReading || waypoint->mapReadingState() == MapReadingState::EndReading)
                list.push_back(waypoint->time());
    if (!list.empty()) return list;
    return std::nullopt;
}

bool Route::isFirstPLInSegment(const ParameterizedLocation& pl) const { return pl.value() <= 0.0; }

bool Route::isLastPLInSegment(const ParameterizedLocation& pl) const {
    return pl.value() >= static_cast<double>(segments_.at(static_cast<size_t>(pl.segmentIndex()))->waypoints().size()) - 1;
}

bool Route::isFirstPL(const ParameterizedLocation& pl) const { return pl <= firstPL(); }

bool Route::isLastPL(const ParameterizedLocation& pl) const { return pl >= lastPL(); }

OptPL Route::getNextPLNode(const ParameterizedLocation& pl, Direction direction) const {
    if (direction == Direction::Forward) {
        if (pl.floor().value() + 1.0 > static_cast<double>(segments_.at(static_cast<size_t>(pl.segmentIndex()))->waypoints().size()) - 1) {
            if (pl.segmentIndex() + 1 > static_cast<int>(segments_.size()) - 1) return std::nullopt;
            return ParameterizedLocation(pl.segmentIndex() + 1, 0.0);
        }
        return ParameterizedLocation(pl.segmentIndex(), pl.floor().value() + 1.0);
    }
    if (pl.ceiling().value() - 1.0 < 0.0) {
        if (pl.segmentIndex() <= 0) return std::nullopt;
        return ParameterizedLocation(pl.segmentIndex() - 1, static_cast<double>(segments_[pl.segmentIndex() - 1]->waypoints().size()) - 1);
    }
    return ParameterizedLocation(pl.segmentIndex(), pl.ceiling().value() - 1.0);
}

bool Route::isFirstSegment(const ParameterizedLocation& pl) const { return pl.segmentIndex() <= 0; }

bool Route::isLastSegment(const ParameterizedLocation& pl) const { return pl.segmentIndex() >= static_cast<int>(segments_.size()) - 1; }

double Route::getAverageSpeed(int currentSegmentIndex, int currentWaypointIndex, DateTime startTime, DateTime endTime) const {
    if (startTime == endTime) {
        startTime = netAddMilliseconds(startTime, -0.5);
        endTime = netAddMilliseconds(endTime, 0.5);
    }
    const RouteSegment& segment = *segments_[currentSegmentIndex];
    if (startTime < segment.firstWaypoint()->time()) startTime = segment.firstWaypoint()->time();
    if (endTime > segment.lastWaypoint()->time()) endTime = segment.lastWaypoint()->time();
    if (startTime == endTime) return 0.0;
    int i = currentWaypointIndex;
    const auto& waypoints = segment.waypoints();
    if (waypoints.at(i)->time() < startTime) {
        while (waypoints.at(i)->time() < startTime) i++;
    } else {
        while (waypoints.at(i)->time() > startTime) i--;
    }
    double distance = 0.0;
    for (; waypoints.at(i)->time() < endTime; i++) {
        const int64_t from = std::max(startTime.ticks(), waypoints[i]->time().ticks());
        const int64_t to = std::min(endTime.ticks(), waypoints.at(i + 1)->time().ticks());
        const int64_t duration = waypoints[i + 1]->time().ticks() - waypoints[i]->time().ticks();
        if (duration != 0) {
            const double fraction = static_cast<double>(to - from) / static_cast<double>(duration);
            distance += fraction * LinearAlgebraUtil::distancePointToPointLongLat(waypoints[i]->longLat(), waypoints[i + 1]->longLat());
        }
    }
    return distance / endTime.subtract(startTime).totalSeconds();
}

ParameterizedLocation Route::getParameterizedLocationOfPreviousWaypoint(const ParameterizedLocation& pl, bool forceAdvance) const {
    if (!pl.isNode()) return ParameterizedLocation(pl.segmentIndex(), pl.floor().value());
    if (pl.value() > 0.0) return ParameterizedLocation(pl.segmentIndex(), pl.value() - (forceAdvance ? 1 : 0));
    if (forceAdvance && pl.segmentIndex() > 0)
        return ParameterizedLocation(pl.segmentIndex() - 1, static_cast<double>(segments_[pl.segmentIndex() - 1]->waypoints().size()) - 1);
    return ParameterizedLocation(pl.segmentIndex(), 0.0);
}

ParameterizedLocation Route::getParameterizedLocationOfNextWaypoint(const ParameterizedLocation& pl, bool forceAdvance) const {
    if (!pl.isNode()) return ParameterizedLocation(pl.segmentIndex(), pl.ceiling().value());
    const double lastIndex = static_cast<double>(segments_.at(static_cast<size_t>(pl.segmentIndex()))->waypoints().size()) - 1;
    if (pl.value() < lastIndex) return ParameterizedLocation(pl.segmentIndex(), pl.value() + (forceAdvance ? 1 : 0));
    if (forceAdvance && pl.segmentIndex() < static_cast<int>(segments_.size()) - 1) return ParameterizedLocation(pl.segmentIndex() + 1, 0.0);
    return ParameterizedLocation(pl.segmentIndex(), lastIndex);
}

WaypointPtr Route::getClosestWaypointFromParameterizedLocation(const ParameterizedLocation& pl) const {
    if (pl.segmentIndex() < 0 || pl.segmentIndex() > static_cast<int>(segments_.size()) - 1) return nullptr;
    const auto& waypoints = segments_[pl.segmentIndex()]->waypoints();
    if (pl.value() < 0.0 || pl.value() > static_cast<double>(waypoints.size()) - 1) return nullptr;
    return waypoints[static_cast<size_t>(pl.value())];
}

WaypointPtr Route::getNextWaypoint(const ParameterizedLocation& pl, bool forceAdvance) const {
    return getClosestWaypointFromParameterizedLocation(getParameterizedLocationOfNextWaypoint(pl, forceAdvance));
}

WaypointPtr Route::getPreviousWaypoint(const ParameterizedLocation& pl, bool forceAdvance) const {
    return getClosestWaypointFromParameterizedLocation(getParameterizedLocationOfPreviousWaypoint(pl, forceAdvance));
}

std::optional<double> Route::getAttributeValueBetweenWaypoints(const Waypoint& w0, const Waypoint& w1, double t, WaypointAttribute attribute) {
    switch (attribute) {
        case WaypointAttribute::MapReadingDuration:
            if (w0.mapReadingState() != MapReadingState::StartReading && w0.mapReadingState() != MapReadingState::Reading) return std::nullopt;
            return attr(w0, WaypointAttribute::MapReadingDuration);
        case WaypointAttribute::MapReadingState:
            return getAttributeValueBetweenWaypoints(w0, w1, t, WaypointAttribute::MapReadingDuration).has_value() ? 1.0 : 0.0;
        case WaypointAttribute::PreviousMapReadingEnd: {
            const std::optional<double> value = attr(w1, WaypointAttribute::PreviousMapReadingEnd);
            if (!value) return std::nullopt;
            return *value - (1.0 - t) * (w1.time() - w0.time()).totalSeconds();
        }
        case WaypointAttribute::NextMapReadingStart: {
            const std::optional<double> value = attr(w0, WaypointAttribute::NextMapReadingStart);
            if (!value) return std::nullopt;
            return *value - t * (w1.time() - w0.time()).totalSeconds();
        }
        default: {
            const std::optional<double> v0 = attr(w0, attribute);
            const std::optional<double> v1 = attr(w1, attribute);
            if (v0 && v1) return *v0 + t * (*v1 - *v0);
            if (!v0 && !v1) return std::nullopt;
            if (!(t < 0.5)) return v1;
            return v0;
        }
    }
}

void Route::calculateSlidingAverageAttributes(WaypointAttribute attribute, const Interval& smoothingInterval) {
    if (attribute != WaypointAttribute::HeartRate && attribute != WaypointAttribute::Altitude)
        throw Exception(QStringLiteral("The 'attribute' parameter must be either WaypointAttribute.HeartRate or WaypointAttribute.Altitude"));
    const bool noSmoothing = smoothingInterval.length() == 0.0;
    const bool attributeExists = containsWaypointAttribute(attribute);
    OptPL windowStart;
    OptPL windowEnd;
    if (!noSmoothing) {
        windowStart = getParameterizedLocationFromTime(netAddSeconds(firstWaypoint()->time(), smoothingInterval.start()));
        windowEnd = getParameterizedLocationFromTime(netAddSeconds(firstWaypoint()->time(), smoothingInterval.end()));
    }
    for (int i = 0; i < static_cast<int>(segments_.size()); i++) {
        const auto& waypoints = segments_[i]->waypoints();
        const int count = static_cast<int>(waypoints.size());
        // Cumulative integral of the attribute over time, per waypoint.
        std::vector<double> integral;
        std::vector<bool> hasValue;
        std::vector<DateTime> times;
        bool anyMissing = false;
        if (attributeExists && !noSmoothing) {
            integral.assign(static_cast<size_t>(count), 0.0);
            hasValue.assign(static_cast<size_t>(count), false);
            times.assign(static_cast<size_t>(count), DateTime());
            if (count > 0) {
                hasValue[0] = waypoints[0]->getOriginalAttribute(attribute).has_value();
                times[0] = waypoints[0]->time();
                anyMissing = !hasValue[0];
            }
            for (int j = 1; j < count; j++) {
                const std::optional<double> v0 = waypoints[j - 1]->getOriginalAttribute(attribute);
                const std::optional<double> v1 = waypoints[j]->getOriginalAttribute(attribute);
                hasValue[j] = v1.has_value();
                times[j] = waypoints[j]->time();
                anyMissing = anyMissing || !hasValue[j];
                if (hasValue[j - 1] && hasValue[j])
                    integral[j] = integral[j - 1] + (times[j] - times[j - 1]).totalSeconds() * (v0.value() + v1.value()) / 2.0;
                else
                    integral[j] = integral[j - 1];
            }
        }
        for (int k = 0; k < count; k++) {
            Waypoint& waypoint = *waypoints[k];
            if (!attributeExists) {
                waypoint.attributes()[attribute] = std::nullopt;
                continue;
            }
            if (noSmoothing) {
                waypoint.attributes()[attribute] = waypoint.getOriginalAttribute(attribute);
                continue;
            }
            windowStart = getParameterizedLocationFromTime(netAddSeconds(waypoint.time(), smoothingInterval.start()), windowStart, Direction::Forward);
            windowEnd = getParameterizedLocationFromTime(netAddSeconds(waypoint.time(), smoothingInterval.end()), windowEnd, Direction::Forward);
            if (!windowStart || !windowEnd) {
                waypoint.attributes()[attribute] = std::nullopt;
                continue;
            }
            if (windowStart->segmentIndex() < i) windowStart = ParameterizedLocation(i, 0.0);
            if (windowEnd->segmentIndex() > i) windowEnd = ParameterizedLocation(i, static_cast<double>(count) - 1);
            double seconds = (getTimeFromParameterizedLocation(*windowEnd) - getTimeFromParameterizedLocation(*windowStart)).totalSeconds();
            double startIntegral;
            int startIndex;
            if (windowStart->isNode()) {
                startIntegral = integral[static_cast<size_t>(windowStart->value())];
                startIndex = static_cast<int>(windowStart->value());
            } else {
                const double fraction = windowStart->value() - std::floor(windowStart->value());
                const int index = static_cast<int>(windowStart->value());
                startIntegral = (1.0 - fraction) * integral[index] + fraction * integral[index + 1];
                startIndex = index;
            }
            double endIntegral;
            int endIndex;
            if (windowEnd->isNode()) {
                endIntegral = integral[static_cast<size_t>(windowEnd->value())];
                endIndex = static_cast<int>(windowEnd->value());
            } else {
                const double fraction = windowEnd->value() - std::floor(windowEnd->value());
                const int index = static_cast<int>(windowEnd->value());
                endIntegral = (1.0 - fraction) * integral[index] + fraction * integral[index + 1];
                endIndex = index + 1;
            }
            if (seconds == 0.0) {
                waypoint.attributes()[attribute] = waypoint.getOriginalAttribute(attribute);
                continue;
            }
            bool windowHasMissingValues = false;
            if (anyMissing) {
                for (int l = startIndex; l <= endIndex; l++) {
                    if (!hasValue[l]) {
                        windowHasMissingValues = true;
                        break;
                    }
                }
            }
            if (!windowHasMissingValues) {
                waypoint.attributes()[attribute] = (endIntegral - startIntegral) / seconds;
                continue;
            }
            // Only integrate over the parts of the window where both ends have values.
            seconds = 0.0;
            double sum = 0.0;
            for (int m = startIndex; m < endIndex; m++) {
                if (hasValue[m] && hasValue[m + 1]) {
                    const double from = std::max(static_cast<double>(m), windowStart->value());
                    const double to = std::min(static_cast<double>(m + 1), windowEnd->value());
                    seconds += (to - from) * (times[m + 1] - times[m]).totalSeconds();
                    sum += (to - from) * (integral[m + 1] - integral[m]);
                }
            }
            waypoint.attributes()[attribute] = (seconds == 0.0) ? std::nullopt : std::optional<double>(sum / seconds);
        }
    }
}

void Route::calculateSpeeds() {
    Interval interval = smoothingIntervals_.at(WaypointAttribute::Speed);
    if (interval.length() == 0.0) {
        const double start = interval.start();
        interval = Interval(start - 0.0005, start + 0.0005);
    }
    OptPL windowStart = getParameterizedLocationFromTime(netAddSeconds(firstWaypoint()->time(), interval.start()));
    OptPL windowEnd = getParameterizedLocationFromTime(netAddSeconds(firstWaypoint()->time(), interval.end()));
    for (int i = 0; i < static_cast<int>(segments_.size()); i++) {
        const auto& waypoints = segments_[i]->waypoints();
        for (const auto& waypointPtr : waypoints) {
            Waypoint& waypoint = *waypointPtr;
            windowStart = getParameterizedLocationFromTime(netAddSeconds(waypoint.time(), interval.start()), windowStart, Direction::Forward);
            windowEnd = getParameterizedLocationFromTime(netAddSeconds(waypoint.time(), interval.end()), windowEnd, Direction::Forward);
            if (windowStart && windowEnd) {
                if (windowStart->segmentIndex() < i) windowStart = ParameterizedLocation(i, 0.0);
                if (windowEnd->segmentIndex() > i) windowEnd = ParameterizedLocation(i, static_cast<double>(waypoints.size()) - 1);
                const double startDistance = getAttributeFromParameterizedLocation(WaypointAttribute::Distance, *windowStart).value();
                const double endDistance = getAttributeFromParameterizedLocation(WaypointAttribute::Distance, *windowEnd).value();
                const double seconds = (getTimeFromParameterizedLocation(*windowEnd) - getTimeFromParameterizedLocation(*windowStart)).totalSeconds();
                waypoint.attributes()[WaypointAttribute::Speed] = (seconds == 0.0) ? 0.0 : (3.6 * (endDistance - startDistance) / seconds);
            } else {
                waypoint.attributes()[WaypointAttribute::Speed] = 0.0;
            }
            waypoint.attributes()[WaypointAttribute::Pace] = ConvertUtil::toPace(attr(waypoint, WaypointAttribute::Speed).value()).totalSeconds();
        }
    }
}

void Route::calculateDirectionDeviationsToNextLap() {
    if (lapTimes_.size() < 2) return;
    int lapIndex = 0;
    OptPL lapStartPL = getParameterizedLocationFromTime(lapTimes_.at(lapIndex));
    OptPL lapEndPL = getParameterizedLocationFromTime(lapTimes_.at(lapIndex + 1));
    Interval interval = smoothingIntervals_.at(WaypointAttribute::DirectionDeviationToNextLap);
    if (interval.length() == 0.0) {
        const double start = interval.start();
        interval = Interval(start - 0.0005, start + 0.0005);
    }
    OptPL windowStart = getParameterizedLocationFromTime(netAddSeconds(firstWaypoint()->time(), interval.start()));
    OptPL windowEnd = getParameterizedLocationFromTime(netAddSeconds(firstWaypoint()->time(), interval.end()));
    const int lapCount = static_cast<int>(lapTimes_.size());
    for (int i = 0; i < static_cast<int>(segments_.size()); i++) {
        const auto& waypoints = segments_[i]->waypoints();
        const int count = static_cast<int>(waypoints.size());
        std::vector<double> directions(static_cast<size_t>(count), 0.0);
        const int savedLapIndex = lapIndex;
        // FastRoute: lapIndex + 1 is clamped; the original indexes past the end of the lap times (and throws) when a
        // later segment starts after the second to last lap.
        const int nextLapIndex = std::min(lapIndex + 1, lapCount - 1);
        const OptPL savedLapStartPL = getParameterizedLocationFromTime(lapTimes_.at(lapIndex));
        const OptPL savedLapEndPL = getParameterizedLocationFromTime(lapTimes_.at(nextLapIndex));
        // Pass 1: the direction of motion at each waypoint, clipped to the current lap.
        for (int j = 0; j < count; j++) {
            const Waypoint& waypoint = *waypoints[j];
            while (waypoint.time() > lapTimes_[lapIndex] && lapIndex < lapCount - 1) {
                lapIndex++;
                lapStartPL = getParameterizedLocationFromTime(lapTimes_[lapIndex - 1]);
                lapEndPL = getParameterizedLocationFromTime(lapTimes_[lapIndex]);
            }
            windowStart = getParameterizedLocationFromTime(netAddSeconds(waypoint.time(), interval.start()), windowStart, Direction::Forward);
            windowEnd = getParameterizedLocationFromTime(netAddSeconds(waypoint.time(), interval.end()), windowEnd, Direction::Forward);
            if (windowStart && windowEnd) {
                if (windowStart->segmentIndex() < i) windowStart = ParameterizedLocation(i, 0.0);
                if (windowEnd->segmentIndex() > i) windowEnd = ParameterizedLocation(i, static_cast<double>(count) - 1);
                if (*windowStart < lapStartPL.value()) windowStart = lapStartPL.value();
                if (*windowEnd > lapEndPL.value()) windowEnd = lapEndPL.value();
                const LongLat l0 = getLocationFromParameterizedLocation(*windowStart);
                const LongLat l1 = getLocationFromParameterizedLocation(*windowEnd);
                const LongLat projectionOrigin = l0 / 2.0 + l1 / 2.0;
                const PointD p0 = l0.project(projectionOrigin);
                const PointD p1 = l1.project(projectionOrigin);
                directions[j] = LinearAlgebraUtil::getAngleD(LinearAlgebraUtil::normalize(p1 - p0));
            } else {
                directions[j] = 0.0;
            }
        }
        // Pass 2: deviation between the direction of motion and the direction to the next lap position.
        lapIndex = savedLapIndex;
        lapStartPL = savedLapStartPL;
        lapEndPL = savedLapEndPL;
        LongLat nextLapLocation = getLocationFromParameterizedLocation(getParameterizedLocationFromTime(lapTimes_.at(nextLapIndex)).value());
        for (int k = 0; k < count; k++) {
            Waypoint& waypoint = *waypoints[k];
            double direction = 0.0 - directions[k] + 90.0;
            if (direction < 0.0) direction += 360.0;
            waypoint.attributes()[WaypointAttribute::Direction] = direction;
            while (waypoint.time() > lapTimes_[lapIndex] && lapIndex < lapCount - 1) {
                lapIndex++;
                nextLapLocation = getLocationFromParameterizedLocation(getParameterizedLocationFromTime(lapTimes_[lapIndex]).value());
            }
            const LongLat projectionOrigin = waypoint.longLat() / 2.0 + nextLapLocation / 2.0;
            const PointD p0 = waypoint.longLat().project(projectionOrigin);
            const PointD p1 = nextLapLocation.project(projectionOrigin);
            const PointD v = LinearAlgebraUtil::normalize(p1 - p0);
            waypoint.attributes()[WaypointAttribute::DirectionDeviationToNextLap] =
                std::abs(LinearAlgebraUtil::getAngleD(v, LinearAlgebraUtil::createNormalizedVectorFromAngleD(directions[k])));
        }
    }
}

void Route::calculateInclinations() {
    const bool altitudeExists = containsWaypointAttribute(WaypointAttribute::Altitude);
    const Interval altitudeInterval(-0.005, 0.005);
    Interval distanceInterval = smoothingIntervals_.at(WaypointAttribute::Altitude);
    if (distanceInterval.length() == 0.0) distanceInterval = altitudeInterval;
    for (int i = 0; i < static_cast<int>(segments_.size()); i++) {
        const auto& waypoints = segments_[i]->waypoints();
        for (int j = 0; j < static_cast<int>(waypoints.size()); j++) {
            Waypoint& waypoint = *waypoints[j];
            if (!altitudeExists) {
                waypoint.attributes()[WaypointAttribute::Inclination] = std::nullopt;
                continue;
            }
            const ParameterizedLocation initialGuess(i, j);
            // Like the original, the search directions are taken from the altitude interval for both lookups.
            const Direction startDirection = !(altitudeInterval.start() < 0.0) ? Direction::Forward : Direction::Backward;
            const Direction endDirection = !(altitudeInterval.end() < 0.0) ? Direction::Forward : Direction::Backward;

            DateTime altitudeStartTime = netAddSeconds(waypoint.time(), altitudeInterval.start());
            DateTime altitudeEndTime = netAddSeconds(waypoint.time(), altitudeInterval.end());
            ParameterizedLocation altitudeStartPL = getParameterizedLocationFromTime(altitudeStartTime, initialGuess, startDirection).value();
            ParameterizedLocation altitudeEndPL = getParameterizedLocationFromTime(altitudeEndTime, initialGuess, endDirection).value();
            if (altitudeStartPL.segmentIndex() < i) {
                altitudeStartPL = ParameterizedLocation(i, 0.0);
                altitudeStartTime = segments_[i]->firstWaypoint()->time();
            }
            if (altitudeEndPL.segmentIndex() > i) {
                altitudeEndPL = ParameterizedLocation(i, static_cast<double>(waypoints.size()) - 1);
                altitudeEndTime = segments_[i]->lastWaypoint()->time();
            }
            const std::optional<double> altitudeDifference =
                optSub(getAttributeFromParameterizedLocation(WaypointAttribute::Altitude, altitudeEndPL),
                       getAttributeFromParameterizedLocation(WaypointAttribute::Altitude, altitudeStartPL));
            const double altitudeSeconds = (altitudeEndTime - altitudeStartTime).totalSeconds();

            DateTime distanceStartTime = netAddSeconds(waypoint.time(), distanceInterval.start());
            DateTime distanceEndTime = netAddSeconds(waypoint.time(), distanceInterval.end());
            ParameterizedLocation distanceStartPL = getParameterizedLocationFromTime(distanceStartTime, initialGuess, startDirection).value();
            ParameterizedLocation distanceEndPL = getParameterizedLocationFromTime(distanceEndTime, initialGuess, endDirection).value();
            if (distanceStartPL.segmentIndex() < i) {
                distanceStartPL = ParameterizedLocation(i, 0.0);
                distanceStartTime = segments_[i]->firstWaypoint()->time();
            }
            if (distanceEndPL.segmentIndex() > i) {
                distanceEndPL = ParameterizedLocation(i, static_cast<double>(waypoints.size()) - 1);
                distanceEndTime = segments_[i]->lastWaypoint()->time();
            }
            const std::optional<double> distanceDifference =
                optSub(getAttributeFromParameterizedLocation(WaypointAttribute::Distance, distanceEndPL),
                       getAttributeFromParameterizedLocation(WaypointAttribute::Distance, distanceStartPL));
            const double distanceSeconds = (distanceEndTime - distanceStartTime).totalSeconds();

            if (!distanceDifference || !altitudeDifference)
                waypoint.attributes()[WaypointAttribute::Inclination] = std::nullopt;
            else if (altitudeSeconds == 0.0 || distanceSeconds == 0.0)
                waypoint.attributes()[WaypointAttribute::Inclination] = 0.0;
            else
                waypoint.attributes()[WaypointAttribute::Inclination] =
                    LinearAlgebraUtil::toDegrees(std::atan2(*altitudeDifference / altitudeSeconds, *distanceDifference / distanceSeconds));
        }
    }
}

void Route::calculateMapReadings() {
    if (waypointAttributeExists_.at(WaypointAttribute::MapReadingDuration)) {
        for (const auto& segment : segments_) {
            const auto& waypoints = segment->waypoints();
            const int count = static_cast<int>(waypoints.size());
            std::optional<double> duration;
            for (int j = 0; j < count; j++) {
                Waypoint& waypoint = *waypoints[j];
                if (waypoint.mapReadingState() == MapReadingState::StartReading) {
                    int k = j + 1;
                    while (waypoints.at(k)->mapReadingState() == MapReadingState::Reading) k++;
                    duration = (waypoints[k]->time() - waypoint.time()).totalSeconds();
                }
                waypoint.attributes()[WaypointAttribute::MapReadingDuration] = duration;
                waypoint.attributes()[WaypointAttribute::MapReadingState] = duration.has_value() ? 1.0 : 0.0;
                if (waypoint.mapReadingState() == MapReadingState::EndReading) duration.reset();
            }
            std::optional<DateTime> previousEnd;
            for (int l = 0; l < count; l++) {
                Waypoint& waypoint = *waypoints[l];
                waypoint.attributes()[WaypointAttribute::PreviousMapReadingEnd] =
                    previousEnd ? std::optional<double>((waypoint.time() - *previousEnd).totalSeconds()) : std::nullopt;
                if (waypoint.mapReadingState() == MapReadingState::EndReading) previousEnd = waypoint.time();
            }
            std::optional<DateTime> nextStart;
            for (int m = count - 1; m >= 0; m--) {
                Waypoint& waypoint = *waypoints[m];
                waypoint.attributes()[WaypointAttribute::NextMapReadingStart] =
                    nextStart ? std::optional<double>((*nextStart - waypoint.time()).totalSeconds()) : std::nullopt;
                if (waypoint.mapReadingState() == MapReadingState::StartReading) nextStart = waypoint.time();
            }
        }
        return;
    }
    for (const auto& segment : segments_) {
        for (const auto& waypoint : segment->waypoints()) {
            waypoint->attributes()[WaypointAttribute::MapReadingState] = std::nullopt;
            waypoint->attributes()[WaypointAttribute::MapReadingDuration] = std::nullopt;
            waypoint->attributes()[WaypointAttribute::PreviousMapReadingEnd] = std::nullopt;
            waypoint->attributes()[WaypointAttribute::NextMapReadingStart] = std::nullopt;
        }
    }
}

int Route::getNextLapIndexFromTime(const DateTime& time) const {
    int low = 0;
    int high = static_cast<int>(lapTimes_.size()) - 1;
    while (high >= low) {
        const int mid = (low + high) / 2;
        if (time < lapTimes_.at(mid)) {
            high = mid - 1;
            continue;
        }
        if (time > lapTimes_.at(mid + 1)) {
            low = mid + 1;
            continue;
        }
        return std::min(mid + 1, static_cast<int>(lapTimes_.size()) - 1);
    }
    return low;
}

bool Route::checkIfWaypointAttributeExists(WaypointAttribute attribute) const {
    for (const auto& segment : segments_) {
        for (const auto& waypoint : segment->waypoints()) {
            switch (attribute) {
                case WaypointAttribute::Altitude:
                    if (waypoint->altitude()) return true;
                    break;
                case WaypointAttribute::HeartRate:
                    if (waypoint->heartRate()) return true;
                    break;
                case WaypointAttribute::MapReadingDuration:
                    if (waypoint->mapReadingState()) return true;
                    break;
                default: break;
            }
        }
    }
    return false;
}

std::vector<RouteSegmentPtr> Route::addMapReadingWaypoints(const std::vector<RouteSegmentPtr>& routeSegments,
                                                           const std::vector<DateTime>& mapReadings) {
    if (mapReadings.empty()) return routeSegments;
    const int readingCount = static_cast<int>(mapReadings.size());
    std::vector<RouteSegmentPtr> list;
    for (const auto& sourceSegment : routeSegments) {
        auto newSegment = std::make_shared<RouteSegment>();
        const auto& sourceWaypoints = sourceSegment->waypoints();
        int waypointIndex = 0;
        int i = -1;  // index of the last map reading time at or before the current waypoint
        for (const auto& sourceWaypoint : sourceWaypoints) {
            while (i < readingCount - 1 && mapReadings[i + 1] <= sourceWaypoint->time()) i++;
            WaypointPtr waypoint = sourceWaypoint->clone();
            if (sourceWaypoint == sourceSegment->firstWaypoint()) {
                waypoint->setMapReadingState((i % 2 == 0) ? MapReadingState::StartReading : MapReadingState::NotReading);
                newSegment->waypoints().push_back(waypoint);
            } else {
                if (sourceWaypoint == sourceSegment->lastWaypoint()) {
                    const auto previousState = newSegment->lastWaypoint()->mapReadingState();
                    waypoint->setMapReadingState(
                        (previousState == MapReadingState::StartReading || previousState == MapReadingState::Reading) ? MapReadingState::EndReading
                                                                                                                      : MapReadingState::NotReading);
                    newSegment->waypoints().push_back(waypoint);
                    break;
                }
                if (i != -1 && mapReadings[i] == waypoint->time())
                    waypoint->setMapReadingState((i % 2 == 0) ? MapReadingState::StartReading : MapReadingState::EndReading);
                else
                    waypoint->setMapReadingState((i % 2 == 0) ? MapReadingState::Reading : MapReadingState::NotReading);
                newSegment->waypoints().push_back(waypoint);
            }
            // Insert interpolated waypoints for the map reading times before the next waypoint.
            const WaypointPtr& nextWaypoint = sourceWaypoints.at(static_cast<size_t>(waypointIndex) + 1);
            for (; i < readingCount - 1 && mapReadings[i + 1] < nextWaypoint->time(); i++) {
                const DateTime time = mapReadings[i + 1];
                const double t = static_cast<double>((time - sourceWaypoint->time()).ticks()) /
                                 static_cast<double>((nextWaypoint->time() - sourceWaypoint->time()).ticks());
                const LongLat longLat = (1.0 - t) * sourceWaypoint->longLat() + t * nextWaypoint->longLat();
                const std::optional<double> altitude =
                    (sourceWaypoint->altitude() && nextWaypoint->altitude())
                        ? std::optional<double>((1.0 - t) * *sourceWaypoint->altitude() + t * *nextWaypoint->altitude())
                        : std::nullopt;
                const std::optional<double> heartRate =
                    (sourceWaypoint->heartRate() && nextWaypoint->heartRate())
                        ? std::optional<double>((1.0 - t) * *sourceWaypoint->heartRate() + t * *nextWaypoint->heartRate())
                        : std::nullopt;
                const MapReadingState state = ((i + 1) % 2 == 0) ? MapReadingState::StartReading : MapReadingState::EndReading;
                newSegment->waypoints().push_back(std::make_shared<Waypoint>(time, longLat, altitude, heartRate, state));
            }
            waypointIndex++;
        }
        list.push_back(newSegment);
    }
    return list;
}

void Route::addTimeOffset(const TimeSpan& offset) {
    for (const auto& segment : segments_)
        for (const auto& waypoint : segment->waypoints()) waypoint->setTime(waypoint->time().add(offset));
}

OptPL Route::getLapStartParameterizedLocation(const ParameterizedLocation& pl) const {
    const DateTime time = getTimeFromParameterizedLocation(pl);
    DateTime lapStart = lapTimes_.at(0);
    for (const DateTime& lapTime : lapTimes_)
        if (lapTime > lapStart && lapTime < time) lapStart = lapTime;
    return getParameterizedLocationFromTime(lapStart, pl, Direction::Backward);
}

OptPL Route::getLapEndParameterizedLocation(const ParameterizedLocation& pl) const {
    const DateTime time = getTimeFromParameterizedLocation(pl);
    DateTime lapEnd = lapTimes_.at(lapTimes_.size() - 1);
    for (const DateTime& lapTime : lapTimes_)
        if (lapTime < lapEnd && lapTime >= time) lapEnd = lapTime;
    return getParameterizedLocationFromTime(lapEnd, pl, Direction::Forward);
}

}  // namespace fr
