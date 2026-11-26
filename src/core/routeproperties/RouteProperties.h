// Port of all concrete QuickRoute.BusinessEntities.RouteProperties classes.
// (One header for all of them to avoid ~80 near-identical files; each class also has a forwarding header
// core/routeproperties/<ClassName>.h.)
//
// Every class has the two C# constructors:
//   momentaneous / from-start: (SessionPtr, ParameterizedLocation location, RetrieveExternalPropertyDelegate)
//   span:                      (SessionPtr, ParameterizedLocation start, ParameterizedLocation end, RetrieveExternalPropertyDelegate)
//   all:                       (SessionPtr, RouteLocations, RetrieveExternalPropertyDelegate)
// Create them with std::make_shared (or RoutePropertyTypes::create(name, ...)).
#pragma once

#include "core/routeproperties/RouteProperty.h"

namespace fr::rp {

#define FR_RP_COMMON(Name)                                                                                           \
public:                                                                                                              \
    static QString staticTypeName() { return QStringLiteral(#Name); }                                                \
    QString typeName() const override { return staticTypeName(); }                                                 \
    QString maxWidthString() const override;                                                                         \
    bool containsValue() const override;                                                                             \
                                                                                                                     \
protected:                                                                                                           \
    void calculate() override;                                                                                       \
    QString valueToString(const RoutePropertyValue& v, const QString& format, const IFormatProvider* provider) const override; \
    using RouteProperty::valueToString;                                                                              \
                                                                                                                     \
public:

#define FR_RP_MOMENTANEOUS(Name)                                                                                     \
    class Name : public RouteMomentaneousProperty {                                                                  \
    public:                                                                                                          \
        Name(const SessionPtr& s, const RouteLocations& l, const RetrieveExternalPropertyDelegate& r)                \
            : RouteMomentaneousProperty(s, l, r) {}                                                                  \
        Name(const SessionPtr& s, const ParameterizedLocation& l, const RetrieveExternalPropertyDelegate& r)         \
            : RouteMomentaneousProperty(s, l, r) {}                                                                  \
        FR_RP_COMMON(Name)

#define FR_RP_FROMSTART(Name)                                                                                        \
    class Name : public RouteFromStartProperty {                                                                     \
    public:                                                                                                          \
        Name(const SessionPtr& s, const RouteLocations& l, const RetrieveExternalPropertyDelegate& r)                \
            : RouteFromStartProperty(s, l, r) {}                                                                     \
        Name(const SessionPtr& s, const ParameterizedLocation& l, const RetrieveExternalPropertyDelegate& r)         \
            : RouteFromStartProperty(s, l, r) {}                                                                     \
        FR_RP_COMMON(Name)

#define FR_RP_SPAN(Name, FromStartName)                                                                              \
    class Name : public RouteSpanProperty {                                                                          \
    public:                                                                                                          \
        Name(const SessionPtr& s, const RouteLocations& l, const RetrieveExternalPropertyDelegate& r)                \
            : RouteSpanProperty(s, l, r) {}                                                                          \
        Name(const SessionPtr& s, const ParameterizedLocation& start, const ParameterizedLocation& end,              \
             const RetrieveExternalPropertyDelegate& r)                                                              \
            : RouteSpanProperty(s, start, end, r) {}                                                                 \
        QString getRouteFromStartPropertyType() const override { return QStringLiteral(#FromStartName); }            \
        FR_RP_COMMON(Name)

#define FR_RP_COMPARE int compareTo(const RouteProperty* other) const override;

#define FR_RP_CIRCLE                                                                                                 \
protected:                                                                                                           \
    double distanceThreshold() const;                                                                                \
    mutable std::optional<double> distanceThreshold_;                                                                \
                                                                                                                     \
public:

// ---- momentaneous ----
FR_RP_MOMENTANEOUS(Altitude) };
FR_RP_MOMENTANEOUS(CircleTime) FR_RP_COMPARE FR_RP_CIRCLE };
FR_RP_MOMENTANEOUS(CircleTimeBackward) FR_RP_COMPARE FR_RP_CIRCLE };
FR_RP_MOMENTANEOUS(CircleTimeForward) FR_RP_COMPARE FR_RP_CIRCLE };
FR_RP_MOMENTANEOUS(Direction) FR_RP_COMPARE };
FR_RP_MOMENTANEOUS(DirectionDeviationToNextLap) FR_RP_COMPARE };
FR_RP_MOMENTANEOUS(HeartRate) };
FR_RP_MOMENTANEOUS(ImageX) };
FR_RP_MOMENTANEOUS(ImageY) };
FR_RP_MOMENTANEOUS(Inclination) };
FR_RP_MOMENTANEOUS(LapNumber) FR_RP_COMPARE };
FR_RP_MOMENTANEOUS(Latitude) };
FR_RP_MOMENTANEOUS(Location) FR_RP_COMPARE };
FR_RP_MOMENTANEOUS(Longitude) };
FR_RP_MOMENTANEOUS(MapReadingDuration) FR_RP_COMPARE };
FR_RP_MOMENTANEOUS(MapReadingState) FR_RP_COMPARE };
FR_RP_MOMENTANEOUS(NextMapReadingStart) FR_RP_COMPARE };
FR_RP_MOMENTANEOUS(Pace) FR_RP_COMPARE };
FR_RP_MOMENTANEOUS(PreviousMapReadingEnd) FR_RP_COMPARE };
FR_RP_MOMENTANEOUS(Speed) };
FR_RP_MOMENTANEOUS(Time) FR_RP_COMPARE };

// ---- span ----
FR_RP_SPAN(AltitudeDifference, AltitudeDifferenceFromStart) };
FR_RP_SPAN(Ascent, AscentFromStart) };
FR_RP_SPAN(AverageDirectionDeviationToNextLap, AverageDirectionDeviationToNextLapFromStart) };
FR_RP_SPAN(AverageHeartRate, AverageHeartRateFromStart) };
FR_RP_SPAN(AverageInclination, AverageInclinationFromStart) };
FR_RP_SPAN(AverageMapReadingTime, AverageMapReadingTimeFromStart) FR_RP_COMPARE };
FR_RP_SPAN(AveragePaceWhenNotReadingMap, AveragePaceWhenNotReadingMapFromStart) FR_RP_COMPARE };
FR_RP_SPAN(AveragePaceWhenReadingMap, AveragePaceWhenReadingMapFromStart) FR_RP_COMPARE };
FR_RP_SPAN(AverageRoutePace, AverageRoutePaceFromStart) FR_RP_COMPARE };
FR_RP_SPAN(AverageRouteSpeed, AverageRouteSpeedFromStart) };
FR_RP_SPAN(AverageStraightLinePace, AverageStraightLinePaceFromStart) FR_RP_COMPARE };
FR_RP_SPAN(AverageStraightLineSpeed, AverageStraightLineSpeedFromStart) };
FR_RP_SPAN(AverageTimeBetweenMapReadings, AverageTimeBetweenMapReadingsFromStart) FR_RP_COMPARE };
FR_RP_SPAN(CircleTimeAtEndOfSpan, CircleTimeAtEndOfSpanFromStart) FR_RP_COMPARE FR_RP_CIRCLE };
FR_RP_SPAN(CircleTimeAtStartOfSpan, CircleTimeAtStartOfSpanFromStart) FR_RP_COMPARE FR_RP_CIRCLE };
FR_RP_SPAN(CircleTimeInSpan, CircleTimeInSpanFromStart) FR_RP_COMPARE FR_RP_CIRCLE };
FR_RP_SPAN(Descent, DescentFromStart) };
FR_RP_SPAN(ElapsedTime, ElapsedTimeFromStart) FR_RP_COMPARE };
FR_RP_SPAN(MapReadingDurationInSpan, MapReadingDurationFromStart) FR_RP_COMPARE };
FR_RP_SPAN(MapReadingPercentage, MapReadingPercentageFromStart) FR_RP_COMPARE };
FR_RP_SPAN(MaxHeartRate, MaxHeartRateFromStart) };
FR_RP_SPAN(MinHeartRate, MinHeartRateFromStart) };
FR_RP_SPAN(NumberOfMapReadings, NumberOfMapReadingsFromStart) FR_RP_COMPARE };
FR_RP_SPAN(RouteDistance, RouteDistanceFromStart) };
FR_RP_SPAN(RouteToStraightLine, RouteToStraightLineFromStart) };
FR_RP_SPAN(StraightLineDistance, StraightLineDistanceFromStart) };

// ---- from start ----
FR_RP_FROMSTART(AltitudeDifferenceFromStart) };
FR_RP_FROMSTART(AscentFromStart) };
FR_RP_FROMSTART(AverageDirectionDeviationToNextLapFromStart) };
FR_RP_FROMSTART(AverageHeartRateFromStart) };
FR_RP_FROMSTART(AverageInclinationFromStart) };
FR_RP_FROMSTART(AverageMapReadingTimeFromStart) FR_RP_COMPARE };
FR_RP_FROMSTART(AveragePaceWhenNotReadingMapFromStart) FR_RP_COMPARE };
FR_RP_FROMSTART(AveragePaceWhenReadingMapFromStart) FR_RP_COMPARE };
FR_RP_FROMSTART(AverageRoutePaceFromStart) FR_RP_COMPARE };
FR_RP_FROMSTART(AverageRouteSpeedFromStart) };
FR_RP_FROMSTART(AverageStraightLinePaceFromStart) FR_RP_COMPARE };
FR_RP_FROMSTART(AverageStraightLineSpeedFromStart) };
FR_RP_FROMSTART(AverageTimeBetweenMapReadingsFromStart) FR_RP_COMPARE };
FR_RP_FROMSTART(CircleTimeAtEndOfSpanFromStart) FR_RP_COMPARE FR_RP_CIRCLE };
FR_RP_FROMSTART(CircleTimeAtStartOfSpanFromStart) FR_RP_COMPARE FR_RP_CIRCLE };
FR_RP_FROMSTART(CircleTimeInSpanFromStart) FR_RP_COMPARE FR_RP_CIRCLE };
FR_RP_FROMSTART(DescentFromStart) };
FR_RP_FROMSTART(ElapsedTimeFromStart) FR_RP_COMPARE };
FR_RP_FROMSTART(MapReadingDurationFromStart) FR_RP_COMPARE };
FR_RP_FROMSTART(MapReadingPercentageFromStart) FR_RP_COMPARE };
FR_RP_FROMSTART(MaxHeartRateFromStart) };
FR_RP_FROMSTART(MinHeartRateFromStart) };
FR_RP_FROMSTART(NumberOfMapReadingsFromStart) FR_RP_COMPARE };
FR_RP_FROMSTART(RouteDistanceFromStart) };
FR_RP_FROMSTART(RouteToStraightLineFromStart) };
FR_RP_FROMSTART(StraightLineDistanceFromStart) };

// ---- BlankRouteProperty ----
class BlankRouteProperty : public RouteProperty {
public:
    BlankRouteProperty() : RouteProperty(nullptr, RouteLocations(OptPL()), {}) {}
    static QString staticTypeName() { return QStringLiteral("BlankRouteProperty"); }
    QString typeName() const override { return staticTypeName(); }
    QString maxWidthString() const override { return toString(); }
    bool containsValue() const override { return false; }

protected:
    void calculate() override { value_ = 0; }
    QString valueToString(const RoutePropertyValue&, const QString&, const IFormatProvider*) const override { return QStringLiteral(""); }
};

}  // namespace fr::rp
