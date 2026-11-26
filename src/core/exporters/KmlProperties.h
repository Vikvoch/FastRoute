// Port of QuickRoute.BusinessEntities.Exporters.KmlProperties.
// FastRoute: toJson()/fromJson() for ApplicationSettings::exportKmlPropertiesJson().
#pragma once

#include "core/Fwd.h"
#include "core/exporters/KmlExportMapType.h"
#include "core/exporters/KmlExportReplayType.h"
#include "core/exporters/KmlExportRouteType.h"
#include "core/exporters/KmlLineStyle.h"
#include "core/exporters/KmlMarkerStyle.h"
#include "core/exporters/KmlReplayTail.h"
#include "core/exporters/KmlRouteAdaptationStyle.h"

#include <vector>

namespace fr::exporters {

class KmlProperties;
using KmlPropertiesPtr = std::shared_ptr<KmlProperties>;

class KmlProperties {
public:
    KmlProperties();
    // C# KmlProperties(RouteLineSettings rls): monochrome color/width of the route line settings.
    explicit KmlProperties(const RouteLineSettings& rls);

    KmlExportMapType mapType() const { return mapType_; }
    void setMapType(KmlExportMapType v) { mapType_ = v; }
    KmlExportRouteType routeType() const { return routeType_; }
    void setRouteType(KmlExportRouteType v) { routeType_ = v; }
    KmlExportReplayType replayType() const { return replayType_; }
    void setReplayType(KmlExportReplayType v) { replayType_ = v; }
    const KmlLineStylePtr& routeLineStyle() const { return routeLineStyle_; }
    void setRouteLineStyle(const KmlLineStylePtr& v) { routeLineStyle_ = v; }
    const KmlMarkerStylePtr& replayMarkerStyle() const { return replayMarkerStyle_; }
    void setReplayMarkerStyle(const KmlMarkerStylePtr& v) { replayMarkerStyle_ = v; }
    const TimeSpan& replayTimeInterval() const { return replayTimeInterval_; }
    void setReplayTimeInterval(const TimeSpan& v) { replayTimeInterval_ = v; }
    std::vector<KmlReplayTailPtr>& replayTails() { return replayTails_; }
    const std::vector<KmlReplayTailPtr>& replayTails() const { return replayTails_; }
    void setReplayTails(const std::vector<KmlReplayTailPtr>& v) { replayTails_ = v; }
    KmlRouteAdaptationStyle routeAdaptionStyle() const { return routeAdaptionStyle_; }
    void setRouteAdaptionStyle(KmlRouteAdaptationStyle v) { routeAdaptionStyle_ = v; }
    bool hasReplayTails() const { return !replayTails_.empty(); }

    KmlPropertiesPtr clone() const;
    QJsonObject toJson() const;
    // Missing keys keep the defaults; an empty object gives the defaults.
    static KmlPropertiesPtr fromJson(const QJsonObject& o);

private:
    static constexpr double replayMarkerSizeFactor = 3.0;
    KmlExportMapType mapType_ = KmlExportMapType::MapAndRoute;
    KmlExportRouteType routeType_ = KmlExportRouteType::None;
    KmlExportReplayType replayType_ = KmlExportReplayType::None;
    KmlLineStylePtr routeLineStyle_;
    KmlMarkerStylePtr replayMarkerStyle_;
    TimeSpan replayTimeInterval_ = TimeSpan(0, 0, 5);
    std::vector<KmlReplayTailPtr> replayTails_;
    KmlRouteAdaptationStyle routeAdaptionStyle_ = KmlRouteAdaptationStyle::NoAdaption;
};

}  // namespace fr::exporters
