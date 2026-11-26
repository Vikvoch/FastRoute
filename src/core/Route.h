// Port of QuickRoute.BusinessEntities.Route.
#pragma once

#include "core/CutType.h"
#include "core/Foundation.h"
#include "core/Fwd.h"
#include "core/RouteSegment.h"
#include "core/Waypoint.h"

#include <map>
#include <optional>
#include <vector>

namespace fr {

class Route {
public:
    using SmoothingIntervalMap = std::map<WaypointAttribute, Interval>;
    using Direction = ParameterizedLocation::Direction;

    class CutRouteData {
    public:
        std::vector<RouteSegmentPtr>& segments() { return segments_; }
        const std::vector<RouteSegmentPtr>& segments() const { return segments_; }
        void setSegments(const std::vector<RouteSegmentPtr>& v) { segments_ = v; }
        CutType cutType() const { return cutType_; }
        void setCutType(CutType v) { cutType_ = v; }
        const WaypointPtr& waypointInsertedAtCut() const { return waypointInsertedAtCut_; }
        void setWaypointInsertedAtCut(const WaypointPtr& v) { waypointInsertedAtCut_ = v; }

    private:
        std::vector<RouteSegmentPtr> segments_;
        CutType cutType_ = CutType::Before;
        WaypointPtr waypointInsertedAtCut_;
    };
    using CutRouteDataPtr = std::shared_ptr<CutRouteData>;

    explicit Route(const std::vector<RouteSegmentPtr>& segments);

    std::vector<RouteSegmentPtr>& segments() { return segments_; }
    const std::vector<RouteSegmentPtr>& segments() const { return segments_; }

    const SmoothingIntervalMap& smoothingIntervals() const { return smoothingIntervals_; }
    // Recalculates the waypoint attributes (like the C# setter).
    void setSmoothingIntervals(const SmoothingIntervalMap& v);

    WaypointPtr firstWaypoint() const;
    WaypointPtr lastWaypoint() const;
    ParameterizedLocation firstPL() const { return ParameterizedLocation(0, 0.0); }
    ParameterizedLocation lastPL() const;

    // OrderedBag<DateTime> in the original; kept sorted.
    const std::vector<DateTime>& lapTimes() const { return lapTimes_; }
    void setLapTimes(const std::vector<DateTime>& v);

    bool suppressWaypointAttributeCalculation() const { return suppressWaypointAttributeCalculation_; }
    void setSuppressWaypointAttributeCalculation(bool v) { suppressWaypointAttributeCalculation_ = v; }

    void initialize();
    void ensureUtcTimes();
    LongLat centerLongLat() const;
    RectangleD boundingProjectedRectangle(const LongLat& projectionOrigin) const;
    RectangleD boundingRectangle() const;

    PointD getProjectedLocationFromParameterizedLocation(const ParameterizedLocation& parameterizedLocation, const LongLat& projectionOrigin) const;
    LongLat getLocationFromParameterizedLocation(const ParameterizedLocation& parameterizedLocation) const;
    DateTime getTimeFromParameterizedLocation(const ParameterizedLocation& parameterizedLocation) const;
    std::optional<double> getOriginalAttributeFromParameterizedLocation(WaypointAttribute attribute,
                                                                        const ParameterizedLocation& parameterizedLocation) const;
    std::optional<double> getAttributeFromParameterizedLocation(WaypointAttribute attribute, const ParameterizedLocation& parameterizedLocation) const;

    // May return nullopt (C# null) e.g. when strict and the time is in a gap between segments.
    OptPL getParameterizedLocationFromTime(const DateTime& time) const;
    OptPL getParameterizedLocationFromTime(const DateTime& time, bool strict) const;
    OptPL getParameterizedLocationFromTime(const DateTime& time, const OptPL& initialGuess, Direction direction) const;
    OptPL getParameterizedLocationFromDistance(double distance) const;

    std::vector<ParameterizedLocation> getEquallySpacedParameterizedLocations(const DateTime& startTime, const DateTime& endTime,
                                                                              const TimeSpan& interval) const;
    std::vector<ParameterizedLocation> getEquallySpacedParameterizedLocations(const DateTime& startTime, const DateTime& endTime,
                                                                              const TimeSpan& interval, const DateTime& referenceTime) const;
    std::vector<DateTime> getEquallySpacedTimes(const DateTime& startTime, const DateTime& endTime, const TimeSpan& interval) const;
    std::vector<DateTime> getEquallySpacedTimes(const DateTime& startTime, const DateTime& endTime, const TimeSpan& interval,
                                                const DateTime& referenceTime) const;
    std::vector<WaypointPtr> getEquallySpacedWaypoints(const DateTime& startTime, const DateTime& endTime, const TimeSpan& interval,
                                                       const DateTime& referenceTime) const;
    std::vector<WaypointPtr> getEquallySpacedWaypoints(const DateTime& startTime, const DateTime& endTime, const TimeSpan& interval) const;

    void calculateWaypointAttributes(bool routeChanged);

    WaypointPtr createWaypointFromParameterizedLocation(const ParameterizedLocation& parameterizedLocation) const;
    WaypointPtr createWaypointFromTime(const DateTime& time) const;

    CutRouteDataPtr cut(const ParameterizedLocation& parameterizedLocation, CutType cutType);
    void unCut(const CutRouteData& cutRouteData);

    std::vector<std::optional<double>> getMomentaneousValueList(WaypointAttribute attribute, const ParameterizedLocation& startPL,
                                                                const ParameterizedLocation& endPL, const TimeSpan& samplingInterval) const;
    std::optional<double> getOrderedValue(WaypointAttribute attribute, double percentage, const TimeSpan& samplingInterval) const;
    std::vector<std::optional<double>> getOrderedValues(WaypointAttribute attribute, const std::vector<double>& percentages,
                                                        const TimeSpan& samplingInterval) const;

    double calculatePaceStandardDeviation(const ParameterizedLocation& start, const ParameterizedLocation& end) const;
    double calculatePaceStandardDeviation(const ParameterizedLocation& start, const ParameterizedLocation& end,
                                          const Interval& slidingAverageInterval) const;
    double calculateSpeedPercentualStandardDeviation(const ParameterizedLocation& start, const ParameterizedLocation& end) const;
    double calculateSpeedPercentualStandardDeviation(const ParameterizedLocation& start, const ParameterizedLocation& end,
                                                     const Interval& slidingAverageInterval) const;
    double calculateAverageDirectionDeviationToNextLap(const ParameterizedLocation& start, const ParameterizedLocation& end) const;

    // Throws (like the C# dictionary indexer) for attributes other than HeartRate, Altitude and MapReadingDuration,
    // or before the attributes have been calculated.
    bool containsWaypointAttribute(WaypointAttribute attribute) const;
    // nullopt (C# null) if there is no map reading information or no map readings.
    std::optional<std::vector<DateTime>> getMapReadingsList() const;

    bool isFirstPLInSegment(const ParameterizedLocation& pl) const;
    bool isLastPLInSegment(const ParameterizedLocation& pl) const;
    bool isFirstPL(const ParameterizedLocation& pl) const;
    bool isLastPL(const ParameterizedLocation& pl) const;
    OptPL getNextPLNode(const ParameterizedLocation& pl, Direction direction) const;
    bool isFirstSegment(const ParameterizedLocation& pl) const;
    bool isLastSegment(const ParameterizedLocation& pl) const;

    static std::vector<RouteSegmentPtr> addMapReadingWaypoints(const std::vector<RouteSegmentPtr>& routeSegments,
                                                               const std::vector<DateTime>& mapReadings);

    void addTimeOffset(const TimeSpan& offset);
    OptPL getLapStartParameterizedLocation(const ParameterizedLocation& pl) const;
    OptPL getLapEndParameterizedLocation(const ParameterizedLocation& pl) const;

private:
    double getAverageSpeed(int currentSegmentIndex, int currentWaypointIndex, DateTime startTime, DateTime endTime) const;
    ParameterizedLocation getParameterizedLocationOfPreviousWaypoint(const ParameterizedLocation& parameterizedLocation, bool forceAdvance) const;
    ParameterizedLocation getParameterizedLocationOfNextWaypoint(const ParameterizedLocation& parameterizedLocation, bool forceAdvance) const;
    WaypointPtr getClosestWaypointFromParameterizedLocation(const ParameterizedLocation& parameterizedLocation) const;
    WaypointPtr getNextWaypoint(const ParameterizedLocation& parameterizedLocation, bool forceAdvance) const;
    WaypointPtr getPreviousWaypoint(const ParameterizedLocation& parameterizedLocation, bool forceAdvance) const;
    static std::optional<double> getAttributeValueBetweenWaypoints(const Waypoint& w0, const Waypoint& w1, double t,
                                                                   WaypointAttribute attribute);
    void calculateSlidingAverageAttributes(WaypointAttribute attribute, const Interval& smoothingInterval);
    void calculateSpeeds();
    void calculateDirectionDeviationsToNextLap();
    void calculateInclinations();
    void calculateMapReadings();
    int getNextLapIndexFromTime(const DateTime& time) const;
    bool checkIfWaypointAttributeExists(WaypointAttribute attribute) const;
    // Collects (pl, waypoint) pairs between start and end, used by the standard deviation calculations.
    std::vector<std::pair<ParameterizedLocation, WaypointPtr>> collectWaypointsBetween(const ParameterizedLocation& start,
                                                                                       const ParameterizedLocation& end) const;

    std::vector<RouteSegmentPtr> segments_;
    std::vector<DateTime> lapTimes_;
    SmoothingIntervalMap smoothingIntervals_;
    bool suppressWaypointAttributeCalculation_ = false;
    std::map<WaypointAttribute, bool> waypointAttributeExists_;  // non-serialized
};

}  // namespace fr
