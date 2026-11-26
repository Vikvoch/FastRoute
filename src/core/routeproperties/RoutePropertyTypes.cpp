#include "core/routeproperties/RoutePropertyTypes.h"

#include "core/Strings.h"
#include "core/routeproperties/RouteProperties.h"

namespace fr::rp {

namespace {
template <typename T>
RoutePropertyTypeInfo entry(RoutePropertyKind kind, QString (*displayNameFn)(), QString (*nameAndValueFn)(), const QString& fromStart) {
    RoutePropertyTypeInfo info;
    info.name = T::staticTypeName();
    info.kind = kind;
    info.displayNameFn = displayNameFn;
    info.nameAndValueFormatFn = nameAndValueFn;
    info.routeFromStartPropertyType = fromStart;
    info.create = [](const SessionPtr& s, const RouteLocations& l, const RetrieveExternalPropertyDelegate& r) -> RoutePropertyPtr {
        return std::make_shared<T>(s, l, r);
    };
    return info;
}
}  // namespace

const std::vector<RoutePropertyTypeInfo>& RoutePropertyTypes::all() {
    static const std::vector<RoutePropertyTypeInfo> types = [] {
        std::vector<RoutePropertyTypeInfo> v{
        entry<Altitude>(RoutePropertyKind::Momentaneous, &Strings::RoutePropertyName_Altitude, &Strings::RoutePropertyNameAndValue_Altitude, QString()),
        entry<CircleTime>(RoutePropertyKind::Momentaneous, nullptr, nullptr, QString()),
        entry<CircleTimeBackward>(RoutePropertyKind::Momentaneous, &Strings::RoutePropertyName_CircleTimeBackward, &Strings::RoutePropertyNameAndValue_CircleTimeBackward, QString()),
        entry<CircleTimeForward>(RoutePropertyKind::Momentaneous, &Strings::RoutePropertyName_CircleTimeForward, &Strings::RoutePropertyNameAndValue_CircleTimeForward, QString()),
        entry<Direction>(RoutePropertyKind::Momentaneous, &Strings::RoutePropertyName_Direction, &Strings::RoutePropertyNameAndValue_Direction, QString()),
        entry<DirectionDeviationToNextLap>(RoutePropertyKind::Momentaneous, &Strings::RoutePropertyName_DirectionDeviationToNextLap, &Strings::RoutePropertyNameAndValue_DirectionDeviationToNextLap, QString()),
        entry<HeartRate>(RoutePropertyKind::Momentaneous, &Strings::RoutePropertyName_HeartRate, &Strings::RoutePropertyNameAndValue_HeartRate, QString()),
        entry<ImageX>(RoutePropertyKind::Momentaneous, &Strings::RoutePropertyName_ImageX, &Strings::RoutePropertyNameAndValue_ImageX, QString()),
        entry<ImageY>(RoutePropertyKind::Momentaneous, &Strings::RoutePropertyName_ImageY, &Strings::RoutePropertyNameAndValue_ImageY, QString()),
        entry<Inclination>(RoutePropertyKind::Momentaneous, &Strings::RoutePropertyName_Inclination, &Strings::RoutePropertyNameAndValue_Inclination, QString()),
        entry<LapNumber>(RoutePropertyKind::Momentaneous, &Strings::RoutePropertyName_LapNumber, &Strings::RoutePropertyNameAndValue_LapNumber, QString()),
        entry<Latitude>(RoutePropertyKind::Momentaneous, &Strings::RoutePropertyName_Latitude, &Strings::RoutePropertyNameAndValue_Latitude, QString()),
        entry<Location>(RoutePropertyKind::Momentaneous, &Strings::RoutePropertyName_Location, &Strings::RoutePropertyNameAndValue_Location, QString()),
        entry<Longitude>(RoutePropertyKind::Momentaneous, &Strings::RoutePropertyName_Longitude, &Strings::RoutePropertyNameAndValue_Longitude, QString()),
        entry<MapReadingDuration>(RoutePropertyKind::Momentaneous, &Strings::RoutePropertyName_MapReadingDuration, &Strings::RoutePropertyNameAndValue_MapReadingDuration, QString()),
        entry<MapReadingState>(RoutePropertyKind::Momentaneous, &Strings::RoutePropertyName_MapReadingState, &Strings::RoutePropertyNameAndValue_MapReadingState, QString()),
        entry<NextMapReadingStart>(RoutePropertyKind::Momentaneous, &Strings::RoutePropertyName_NextMapReadingStart, &Strings::RoutePropertyNameAndValue_NextMapReadingStart, QString()),
        entry<Pace>(RoutePropertyKind::Momentaneous, &Strings::RoutePropertyName_Pace, &Strings::RoutePropertyNameAndValue_Pace, QString()),
        entry<PreviousMapReadingEnd>(RoutePropertyKind::Momentaneous, &Strings::RoutePropertyName_PreviousMapReadingEnd, &Strings::RoutePropertyNameAndValue_PreviousMapReadingEnd, QString()),
        entry<Speed>(RoutePropertyKind::Momentaneous, &Strings::RoutePropertyName_Speed, &Strings::RoutePropertyNameAndValue_Speed, QString()),
        entry<Time>(RoutePropertyKind::Momentaneous, &Strings::RoutePropertyName_Time, &Strings::RoutePropertyNameAndValue_Time, QString()),
        entry<AltitudeDifference>(RoutePropertyKind::Span, &Strings::RoutePropertyName_AltitudeDifference, &Strings::RoutePropertyNameAndValue_AltitudeDifference, QStringLiteral("AltitudeDifferenceFromStart")),
        entry<Ascent>(RoutePropertyKind::Span, &Strings::RoutePropertyName_Ascent, &Strings::RoutePropertyNameAndValue_Ascent, QStringLiteral("AscentFromStart")),
        entry<AverageDirectionDeviationToNextLap>(RoutePropertyKind::Span, &Strings::RoutePropertyName_AverageDirectionDeviationToNextLap, &Strings::RoutePropertyNameAndValue_AverageDirectionDeviationToNextLap, QStringLiteral("AverageDirectionDeviationToNextLapFromStart")),
        entry<AverageHeartRate>(RoutePropertyKind::Span, &Strings::RoutePropertyName_AverageHeartRate, &Strings::RoutePropertyNameAndValue_AverageHeartRate, QStringLiteral("AverageHeartRateFromStart")),
        entry<AverageInclination>(RoutePropertyKind::Span, &Strings::RoutePropertyName_AverageInclination, &Strings::RoutePropertyNameAndValue_AverageInclination, QStringLiteral("AverageInclinationFromStart")),
        entry<AverageMapReadingTime>(RoutePropertyKind::Span, &Strings::RoutePropertyName_AverageMapReadingTime, &Strings::RoutePropertyNameAndValue_AverageMapReadingTime, QStringLiteral("AverageMapReadingTimeFromStart")),
        entry<AveragePaceWhenNotReadingMap>(RoutePropertyKind::Span, &Strings::RoutePropertyName_AveragePaceWhenNotReadingMap, &Strings::RoutePropertyNameAndValue_AveragePaceWhenNotReadingMap, QStringLiteral("AveragePaceWhenNotReadingMapFromStart")),
        entry<AveragePaceWhenReadingMap>(RoutePropertyKind::Span, &Strings::RoutePropertyName_AveragePaceWhenReadingMap, &Strings::RoutePropertyNameAndValue_AveragePaceWhenReadingMap, QStringLiteral("AveragePaceWhenReadingMapFromStart")),
        entry<AverageRoutePace>(RoutePropertyKind::Span, &Strings::RoutePropertyName_AverageRoutePace, &Strings::RoutePropertyNameAndValue_AverageRoutePace, QStringLiteral("AverageRoutePaceFromStart")),
        entry<AverageRouteSpeed>(RoutePropertyKind::Span, &Strings::RoutePropertyName_AverageRouteSpeed, &Strings::RoutePropertyNameAndValue_AverageRouteSpeed, QStringLiteral("AverageRouteSpeedFromStart")),
        entry<AverageStraightLinePace>(RoutePropertyKind::Span, &Strings::RoutePropertyName_AverageStraightLinePace, &Strings::RoutePropertyNameAndValue_AverageStraightLinePace, QStringLiteral("AverageStraightLinePaceFromStart")),
        entry<AverageStraightLineSpeed>(RoutePropertyKind::Span, &Strings::RoutePropertyName_AverageStraightLineSpeed, &Strings::RoutePropertyNameAndValue_AverageStraightLineSpeed, QStringLiteral("AverageStraightLineSpeedFromStart")),
        entry<AverageTimeBetweenMapReadings>(RoutePropertyKind::Span, &Strings::RoutePropertyName_AverageTimeBetweenMapReadings, &Strings::RoutePropertyNameAndValue_AverageTimeBetweenMapReadings, QStringLiteral("AverageTimeBetweenMapReadingsFromStart")),
        entry<CircleTimeAtEndOfSpan>(RoutePropertyKind::Span, &Strings::RoutePropertyName_CircleTimeAtEndOfSpan, &Strings::RoutePropertyNameAndValue_CircleTimeAtEndOfSpan, QStringLiteral("CircleTimeAtEndOfSpanFromStart")),
        entry<CircleTimeAtStartOfSpan>(RoutePropertyKind::Span, &Strings::RoutePropertyName_CircleTimeAtStartOfSpan, &Strings::RoutePropertyNameAndValue_CircleTimeAtStartOfSpan, QStringLiteral("CircleTimeAtStartOfSpanFromStart")),
        entry<CircleTimeInSpan>(RoutePropertyKind::Span, nullptr, nullptr, QStringLiteral("CircleTimeInSpanFromStart")),
        entry<Descent>(RoutePropertyKind::Span, &Strings::RoutePropertyName_Descent, &Strings::RoutePropertyNameAndValue_Descent, QStringLiteral("DescentFromStart")),
        entry<ElapsedTime>(RoutePropertyKind::Span, &Strings::RoutePropertyName_ElapsedTime, &Strings::RoutePropertyNameAndValue_ElapsedTime, QStringLiteral("ElapsedTimeFromStart")),
        entry<MapReadingDurationInSpan>(RoutePropertyKind::Span, &Strings::RoutePropertyName_MapReadingDurationInSpan, &Strings::RoutePropertyNameAndValue_MapReadingDurationInSpan, QStringLiteral("MapReadingDurationFromStart")),
        entry<MapReadingPercentage>(RoutePropertyKind::Span, &Strings::RoutePropertyName_MapReadingPercentage, &Strings::RoutePropertyNameAndValue_MapReadingPercentage, QStringLiteral("MapReadingPercentageFromStart")),
        entry<MaxHeartRate>(RoutePropertyKind::Span, &Strings::RoutePropertyName_MaxHeartRate, &Strings::RoutePropertyNameAndValue_MaxHeartRate, QStringLiteral("MaxHeartRateFromStart")),
        entry<MinHeartRate>(RoutePropertyKind::Span, &Strings::RoutePropertyName_MinHeartRate, &Strings::RoutePropertyNameAndValue_MinHeartRate, QStringLiteral("MinHeartRateFromStart")),
        entry<NumberOfMapReadings>(RoutePropertyKind::Span, &Strings::RoutePropertyName_NumberOfMapReadings, &Strings::RoutePropertyNameAndValue_NumberOfMapReadings, QStringLiteral("NumberOfMapReadingsFromStart")),
        entry<RouteDistance>(RoutePropertyKind::Span, &Strings::RoutePropertyName_RouteDistance, &Strings::RoutePropertyNameAndValue_RouteDistance, QStringLiteral("RouteDistanceFromStart")),
        entry<RouteToStraightLine>(RoutePropertyKind::Span, &Strings::RoutePropertyName_RouteToStraightLine, &Strings::RoutePropertyNameAndValue_RouteToStraightLine, QStringLiteral("RouteToStraightLineFromStart")),
        entry<StraightLineDistance>(RoutePropertyKind::Span, &Strings::RoutePropertyName_StraightLineDistance, &Strings::RoutePropertyNameAndValue_StraightLineDistance, QStringLiteral("StraightLineDistanceFromStart")),
        entry<AltitudeDifferenceFromStart>(RoutePropertyKind::FromStart, &Strings::RoutePropertyName_AltitudeDifferenceFromStart, &Strings::RoutePropertyNameAndValue_AltitudeDifferenceFromStart, QString()),
        entry<AscentFromStart>(RoutePropertyKind::FromStart, &Strings::RoutePropertyName_AscentFromStart, &Strings::RoutePropertyNameAndValue_AscentFromStart, QString()),
        entry<AverageDirectionDeviationToNextLapFromStart>(RoutePropertyKind::FromStart, &Strings::RoutePropertyName_AverageDirectionDeviationToNextLapFromStart, &Strings::RoutePropertyNameAndValue_AverageDirectionDeviationToNextLapFromStart, QString()),
        entry<AverageHeartRateFromStart>(RoutePropertyKind::FromStart, &Strings::RoutePropertyName_AverageHeartRateFromStart, &Strings::RoutePropertyNameAndValue_AverageHeartRateFromStart, QString()),
        entry<AverageInclinationFromStart>(RoutePropertyKind::FromStart, &Strings::RoutePropertyName_AverageInclinationFromStart, &Strings::RoutePropertyNameAndValue_AverageInclinationFromStart, QString()),
        entry<AverageMapReadingTimeFromStart>(RoutePropertyKind::FromStart, &Strings::RoutePropertyName_AverageMapReadingTimeFromStart, &Strings::RoutePropertyNameAndValue_AverageMapReadingTimeFromStart, QString()),
        entry<AveragePaceWhenNotReadingMapFromStart>(RoutePropertyKind::FromStart, &Strings::RoutePropertyName_AveragePaceWhenNotReadingMapFromStart, &Strings::RoutePropertyNameAndValue_AveragePaceWhenNotReadingMapFromStart, QString()),
        entry<AveragePaceWhenReadingMapFromStart>(RoutePropertyKind::FromStart, &Strings::RoutePropertyName_AveragePaceWhenReadingMapFromStart, &Strings::RoutePropertyNameAndValue_AveragePaceWhenReadingMapFromStart, QString()),
        entry<AverageRoutePaceFromStart>(RoutePropertyKind::FromStart, &Strings::RoutePropertyName_AverageRoutePaceFromStart, &Strings::RoutePropertyNameAndValue_AverageRoutePaceFromStart, QString()),
        entry<AverageRouteSpeedFromStart>(RoutePropertyKind::FromStart, &Strings::RoutePropertyName_AverageRouteSpeedFromStart, &Strings::RoutePropertyNameAndValue_AverageRouteSpeedFromStart, QString()),
        entry<AverageStraightLinePaceFromStart>(RoutePropertyKind::FromStart, &Strings::RoutePropertyName_AverageStraightLinePaceFromStart, &Strings::RoutePropertyNameAndValue_AverageStraightLinePaceFromStart, QString()),
        entry<AverageStraightLineSpeedFromStart>(RoutePropertyKind::FromStart, &Strings::RoutePropertyName_AverageStraightLineSpeedFromStart, &Strings::RoutePropertyNameAndValue_AverageStraightLineSpeedFromStart, QString()),
        entry<AverageTimeBetweenMapReadingsFromStart>(RoutePropertyKind::FromStart, &Strings::RoutePropertyName_AverageTimeBetweenMapReadingsFromStart, &Strings::RoutePropertyNameAndValue_AverageTimeBetweenMapReadingsFromStart, QString()),
        entry<CircleTimeAtEndOfSpanFromStart>(RoutePropertyKind::FromStart, &Strings::RoutePropertyName_CircleTimeAtEndOfSpanFromStart, &Strings::RoutePropertyNameAndValue_CircleTimeAtEndOfSpanFromStart, QString()),
        entry<CircleTimeAtStartOfSpanFromStart>(RoutePropertyKind::FromStart, &Strings::RoutePropertyName_CircleTimeAtStartOfSpanFromStart, &Strings::RoutePropertyNameAndValue_CircleTimeAtStartOfSpanFromStart, QString()),
        entry<CircleTimeInSpanFromStart>(RoutePropertyKind::FromStart, nullptr, nullptr, QString()),
        entry<DescentFromStart>(RoutePropertyKind::FromStart, &Strings::RoutePropertyName_DescentFromStart, &Strings::RoutePropertyNameAndValue_DescentFromStart, QString()),
        entry<ElapsedTimeFromStart>(RoutePropertyKind::FromStart, &Strings::RoutePropertyName_ElapsedTimeFromStart, &Strings::RoutePropertyNameAndValue_ElapsedTimeFromStart, QString()),
        entry<MapReadingDurationFromStart>(RoutePropertyKind::FromStart, &Strings::RoutePropertyName_MapReadingDurationFromStart, &Strings::RoutePropertyNameAndValue_MapReadingDurationFromStart, QString()),
        entry<MapReadingPercentageFromStart>(RoutePropertyKind::FromStart, &Strings::RoutePropertyName_MapReadingPercentageFromStart, &Strings::RoutePropertyNameAndValue_MapReadingPercentageFromStart, QString()),
        entry<MaxHeartRateFromStart>(RoutePropertyKind::FromStart, &Strings::RoutePropertyName_MaxHeartRateFromStart, &Strings::RoutePropertyNameAndValue_MaxHeartRateFromStart, QString()),
        entry<MinHeartRateFromStart>(RoutePropertyKind::FromStart, &Strings::RoutePropertyName_MinHeartRateFromStart, &Strings::RoutePropertyNameAndValue_MinHeartRateFromStart, QString()),
        entry<NumberOfMapReadingsFromStart>(RoutePropertyKind::FromStart, &Strings::RoutePropertyName_NumberOfMapReadingsFromStart, &Strings::RoutePropertyNameAndValue_NumberOfMapReadingsFromStart, QString()),
        entry<RouteDistanceFromStart>(RoutePropertyKind::FromStart, &Strings::RoutePropertyName_RouteDistanceFromStart, &Strings::RoutePropertyNameAndValue_RouteDistanceFromStart, QString()),
        entry<RouteToStraightLineFromStart>(RoutePropertyKind::FromStart, &Strings::RoutePropertyName_RouteToStraightLineFromStart, &Strings::RoutePropertyNameAndValue_RouteToStraightLineFromStart, QString()),
        entry<StraightLineDistanceFromStart>(RoutePropertyKind::FromStart, &Strings::RoutePropertyName_StraightLineDistanceFromStart, &Strings::RoutePropertyNameAndValue_StraightLineDistanceFromStart, QString()),
        };
        RoutePropertyTypeInfo blank;
        blank.name = BlankRouteProperty::staticTypeName();
        blank.kind = RoutePropertyKind::Blank;
        blank.create = [](const SessionPtr&, const RouteLocations&, const RetrieveExternalPropertyDelegate&) -> RoutePropertyPtr {
            return std::make_shared<BlankRouteProperty>();
        };
        v.push_back(blank);
        return v;
    }();
    return types;
}

const RoutePropertyTypeInfo* RoutePropertyTypes::find(const QString& name) {
    for (const auto& t : all())
        if (t.name == name) return &t;
    return nullptr;
}

RoutePropertyPtr RoutePropertyTypes::create(const QString& name, const SessionPtr& session, const RouteLocations& locations,
                                            const RetrieveExternalPropertyDelegate& retrieveExternalProperty) {
    const auto* t = find(name);
    return t ? t->create(session, locations, retrieveExternalProperty) : nullptr;
}

QString RoutePropertyTypes::displayName(const QString& name) {
    const auto* t = find(name);
    return t ? t->displayName() : name;
}

bool RoutePropertyTypes::isSpan(const QString& name) {
    const auto* t = find(name);
    return t && t->kind == RoutePropertyKind::Span;
}
bool RoutePropertyTypes::isFromStart(const QString& name) {
    const auto* t = find(name);
    return t && t->kind == RoutePropertyKind::FromStart;
}
bool RoutePropertyTypes::isMomentaneous(const QString& name) {
    const auto* t = find(name);
    return t && t->kind == RoutePropertyKind::Momentaneous;
}

RoutePropertyType makeRoutePropertyType(const RouteProperty& p) {
    RoutePropertyType t(p.typeName());
    if (auto m = dynamic_cast<const RouteMomentaneousProperty*>(&p)) t.setMomentaneousLocation(m->locations().location());
    if (auto sp = dynamic_cast<const RouteSpanProperty*>(&p)) {
        t.setSpanStart(sp->locations().start());
        t.setSpanEnd(sp->locations().end());
    }
    return t;
}

}  // namespace fr::rp
