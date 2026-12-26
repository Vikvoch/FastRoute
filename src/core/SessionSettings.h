// Port of QuickRoute.BusinessEntities.SessionSettings.
#pragma once

#include "core/Foundation.h"
#include "core/Fwd.h"
#include "core/IMarkerDrawer.h"
#include "core/MarkerType.h"
#include "core/RouteLineSettings.h"

#include <QJsonObject>

#include <map>
#include <optional>

namespace fr {

class SessionSettings {
public:
    using SmoothingIntervalMap = std::map<WaypointAttribute, Interval>;
    using RouteLineSettingsMap = std::map<WaypointAttribute, RouteLineSettingsPtr>;
    using MarkerDrawerMap = std::map<MarkerType, IMarkerDrawerPtr>;

    SessionSettings();

    // Lazily recreated from the legacy speedSmoothingInterval when null (old files), like the original.
    SmoothingIntervalMap& smoothingIntervals();
    const SmoothingIntervalMap& smoothingIntervals() const;
    void setSmoothingIntervals(const SmoothingIntervalMap& v) { smoothingIntervals_ = v; }
    // For deserialisers of old .qrt files where the dictionary is missing (null).
    void setSmoothingIntervalsNull() { smoothingIntervals_.reset(); }

    // Legacy field (QuickRoute < 2.0 files); only used when smoothingIntervals is null.
    const Interval& speedSmoothingInterval() const { return speedSmoothingInterval_; }
    void setSpeedSmoothingInterval(const Interval& v) { speedSmoothingInterval_ = v; }

    RouteLineSettingsMap& routeLineSettingsCollection() { return routeLineSettingsCollection_; }
    const RouteLineSettingsMap& routeLineSettingsCollection() const { return routeLineSettingsCollection_; }
    void setRouteLineSettingsCollection(const RouteLineSettingsMap& v) { routeLineSettingsCollection_ = v; }

    MarkerDrawerMap& markerDrawers() { return markerDrawers_; }
    const MarkerDrawerMap& markerDrawers() const { return markerDrawers_; }
    void setMarkerDrawers(const MarkerDrawerMap& v) { markerDrawers_ = v; }

    double circleTimeRadius() const { return circleTimeRadius_; }
    void setCircleTimeRadius(double v) { circleTimeRadius_ = v; }

    static SmoothingIntervalMap createDefaultSmoothingIntervals();
    static RouteLineSettingsMap createDefaultRouteLineSettingsCollection();
    static MarkerDrawerMap createDefaultMarkerDrawers();

    // FastRoute: the default route line is less transparent than QuickRoute's, which was hard to see. Replaces the gradients
    // that are still QuickRoute's defaults, and leaves the ones the user picked.
    void replaceFaintDefaultColors();

    // Deep copy (the original used a BinaryFormatter round-trip).
    SessionSettingsPtr copy() const;

    // FastRoute JSON persistence; missing keys fall back to the defaults.
    QJsonObject toJson() const;
    static SessionSettingsPtr fromJson(const QJsonObject& o);

private:
    Interval speedSmoothingInterval_ = Interval(0.0, 0.0);
    mutable std::optional<SmoothingIntervalMap> smoothingIntervals_;
    RouteLineSettingsMap routeLineSettingsCollection_;
    MarkerDrawerMap markerDrawers_;
    double circleTimeRadius_ = 45.0;
};

}  // namespace fr
