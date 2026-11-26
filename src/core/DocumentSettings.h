// Port of QuickRoute.BusinessEntities.DocumentSettings.
#pragma once

#include "core/ColorRangeIntervalSliderSettings.h"
#include "core/Foundation.h"
#include "core/Fwd.h"
#include "core/LapHistogramSettings.h"
#include "core/SessionSettings.h"

#include <QJsonObject>

#include <map>

namespace fr {

class DocumentSettings {
public:
    using ColorRangeIntervalSliderSettingsMap = std::map<WaypointAttribute, ColorRangeIntervalSliderSettingsPtr>;
    using LapHistogramSettingsMap = std::map<WaypointAttribute, LapHistogramSettingsPtr>;

    DocumentSettings();

    const SessionSettingsPtr& defaultSessionSettings() const { return defaultSessionSettings_; }
    void setDefaultSessionSettings(const SessionSettingsPtr& v) { defaultSessionSettings_ = v; }

    ColorRangeIntervalSliderSettingsMap& colorRangeIntervalSliderSettings() { return colorRangeIntervalSliderSettings_; }
    const ColorRangeIntervalSliderSettingsMap& colorRangeIntervalSliderSettings() const { return colorRangeIntervalSliderSettings_; }
    void setColorRangeIntervalSliderSettings(const ColorRangeIntervalSliderSettingsMap& v) { colorRangeIntervalSliderSettings_ = v; }

    LapHistogramSettingsMap& lapHistogramSettings() { return lapHistogramSettings_; }
    const LapHistogramSettingsMap& lapHistogramSettings() const { return lapHistogramSettings_; }
    void setLapHistogramSettings(const LapHistogramSettingsMap& v) { lapHistogramSettings_ = v; }

    static ColorRangeIntervalSliderSettingsMap createDefaultColorRangeIntervalSliderSettings();
    static LapHistogramSettingsMap createDefaultLapHistogramSettings();

    // Deep copy (the original used a BinaryFormatter round-trip).
    DocumentSettingsPtr copy() const;

    // FastRoute JSON persistence; missing keys fall back to the defaults.
    QJsonObject toJson() const;
    static DocumentSettingsPtr fromJson(const QJsonObject& o);

private:
    SessionSettingsPtr defaultSessionSettings_;
    ColorRangeIntervalSliderSettingsMap colorRangeIntervalSliderSettings_;
    LapHistogramSettingsMap lapHistogramSettings_;
};

}  // namespace fr
