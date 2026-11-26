#include "core/DocumentSettings.h"

namespace fr {

DocumentSettings::DocumentSettings()
    : defaultSessionSettings_(std::make_shared<SessionSettings>()),
      colorRangeIntervalSliderSettings_(createDefaultColorRangeIntervalSliderSettings()),
      lapHistogramSettings_(createDefaultLapHistogramSettings()) {}

DocumentSettings::ColorRangeIntervalSliderSettingsMap DocumentSettings::createDefaultColorRangeIntervalSliderSettings() {
    ColorRangeIntervalSliderSettingsMap d;
    d[WaypointAttribute::Pace] = std::make_shared<ColorRangeIntervalSliderSettings>(0.0, 600.0);
    d[WaypointAttribute::Speed] = std::make_shared<ColorRangeIntervalSliderSettings>(0.0, 20.0);
    d[WaypointAttribute::HeartRate] = std::make_shared<ColorRangeIntervalSliderSettings>(100.0, 200.0);
    d[WaypointAttribute::Altitude] = std::make_shared<ColorRangeIntervalSliderSettings>(0.0, 500.0);
    d[WaypointAttribute::DirectionDeviationToNextLap] = std::make_shared<ColorRangeIntervalSliderSettings>(0.0, 90.0);
    d[WaypointAttribute::MapReadingDuration] = std::make_shared<ColorRangeIntervalSliderSettings>(0.0, 10.0);
    return d;
}

DocumentSettings::LapHistogramSettingsMap DocumentSettings::createDefaultLapHistogramSettings() {
    LapHistogramSettingsMap d;
    d[WaypointAttribute::Pace] = std::make_shared<LapHistogramSettings>(10.0);
    d[WaypointAttribute::Speed] = std::make_shared<LapHistogramSettings>(0.5);
    d[WaypointAttribute::HeartRate] = std::make_shared<LapHistogramSettings>(2.0);
    d[WaypointAttribute::Altitude] = std::make_shared<LapHistogramSettings>(10.0);
    d[WaypointAttribute::DirectionDeviationToNextLap] = std::make_shared<LapHistogramSettings>(2.0);
    d[WaypointAttribute::MapReadingDuration] = std::make_shared<LapHistogramSettings>(1.0);
    return d;
}

DocumentSettingsPtr DocumentSettings::copy() const {
    auto s = std::make_shared<DocumentSettings>(*this);
    if (defaultSessionSettings_) s->defaultSessionSettings_ = defaultSessionSettings_->copy();
    for (auto& [key, v] : s->colorRangeIntervalSliderSettings_)
        if (v) v = v->copy();
    for (auto& [key, v] : s->lapHistogramSettings_)
        if (v) v = v->copy();
    return s;
}

QJsonObject DocumentSettings::toJson() const {
    QJsonObject o;
    if (defaultSessionSettings_) o["defaultSessionSettings"] = defaultSessionSettings_->toJson();
    QJsonObject crs;
    for (const auto& [attr, v] : colorRangeIntervalSliderSettings_)
        if (v) crs[toString(attr)] = v->toJson();
    o["colorRangeIntervalSliderSettings"] = crs;
    QJsonObject lhs;
    for (const auto& [attr, v] : lapHistogramSettings_)
        if (v) lhs[toString(attr)] = v->toJson();
    o["lapHistogramSettings"] = lhs;
    return o;
}

DocumentSettingsPtr DocumentSettings::fromJson(const QJsonObject& o) {
    auto s = std::make_shared<DocumentSettings>();  // defaults
    if (o.value("defaultSessionSettings").isObject())
        s->defaultSessionSettings_ = SessionSettings::fromJson(o.value("defaultSessionSettings").toObject());
    const QJsonObject crs = o.value("colorRangeIntervalSliderSettings").toObject();
    for (auto it = crs.begin(); it != crs.end(); ++it) {
        const auto attr = waypointAttributeFromString(it.key());
        if (!attr) continue;
        auto& slot = s->colorRangeIntervalSliderSettings_[*attr];
        slot = ColorRangeIntervalSliderSettings::fromJson(it.value().toObject(), slot ? slot->minValue() : 0.0,
                                                          slot ? slot->maxValue() : 0.0);
    }
    const QJsonObject lhs = o.value("lapHistogramSettings").toObject();
    for (auto it = lhs.begin(); it != lhs.end(); ++it) {
        const auto attr = waypointAttributeFromString(it.key());
        if (!attr) continue;
        auto& slot = s->lapHistogramSettings_[*attr];
        slot = LapHistogramSettings::fromJson(it.value().toObject(), slot ? slot->binWidth() : 0.0);
    }
    return s;
}

}  // namespace fr
