// Port of QuickRoute.BusinessEntities.Exporters.KmlMultipleFileExporterProperties.
// FastRoute: toJson()/fromJson() for ApplicationSettings::exportKmlMultipleFilePropertiesJson().
#pragma once

#include "core/exporters/KmlReplayTail.h"

#include <QColor>

#include <vector>

namespace fr::exporters {

class KmlMultipleFileExporterProperties;
using KmlMultipleFileExporterPropertiesPtr = std::shared_ptr<KmlMultipleFileExporterProperties>;

class KmlMultipleFileExporterProperties {
public:
    KmlMultipleFileExporterProperties();

    bool includeRoutes() const { return includeRoutes_; }
    void setIncludeRoutes(bool v) { includeRoutes_ = v; }
    bool includeReplay() const { return includeReplay_; }
    void setIncludeReplay(bool v) { includeReplay_ = v; }
    bool massStart() const { return massStart_; }
    void setMassStart(bool v) { massStart_ = v; }
    bool compactRouteSegments() const { return compactRouteSegments_; }
    void setCompactRouteSegments(bool v) { compactRouteSegments_ = v; }
    std::vector<QColor>& colors() { return colors_; }
    const std::vector<QColor>& colors() const { return colors_; }
    void setColors(const std::vector<QColor>& v) { colors_ = v; }
    const TimeSpan& replayTimeInterval() const { return replayTimeInterval_; }
    void setReplayTimeInterval(const TimeSpan& v) { replayTimeInterval_ = v; }
    std::vector<KmlReplayTailPtr>& replayTails() { return replayTails_; }
    const std::vector<KmlReplayTailPtr>& replayTails() const { return replayTails_; }
    void setReplayTails(const std::vector<KmlReplayTailPtr>& v) { replayTails_ = v; }
    double routeLineWidth() const { return routeLineWidth_; }
    void setRouteLineWidth(double v) { routeLineWidth_ = v; }
    bool replayRestartAfterEachLap() const { return replayRestartAfterEachLap_; }
    void setReplayRestartAfterEachLap(bool v) { replayRestartAfterEachLap_ = v; }
    bool hasReplayTails() const { return !replayTails_.empty(); }

    KmlMultipleFileExporterPropertiesPtr clone() const;
    QJsonObject toJson() const;
    static KmlMultipleFileExporterPropertiesPtr fromJson(const QJsonObject& o);

private:
    bool includeRoutes_ = true;
    bool includeReplay_ = false;
    bool massStart_ = true;
    bool compactRouteSegments_ = true;
    std::vector<QColor> colors_;
    TimeSpan replayTimeInterval_ = TimeSpan(0, 0, 5);
    std::vector<KmlReplayTailPtr> replayTails_;
    double routeLineWidth_ = 6.0;
    bool replayRestartAfterEachLap_ = false;
};

}  // namespace fr::exporters
