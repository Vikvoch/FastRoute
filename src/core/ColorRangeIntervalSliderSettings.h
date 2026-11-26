// Port of QuickRoute.BusinessEntities.ColorRangeIntervalSliderSettings.
#pragma once

#include "core/Fwd.h"

#include <QJsonObject>

namespace fr {

class ColorRangeIntervalSliderSettings {
public:
    ColorRangeIntervalSliderSettings(double minValue, double maxValue) : minValue_(minValue), maxValue_(maxValue) {}

    double minValue() const { return minValue_; }
    void setMinValue(double v) { minValue_ = v; }
    double maxValue() const { return maxValue_; }
    void setMaxValue(double v) { maxValue_ = v; }

    ColorRangeIntervalSliderSettingsPtr copy() const { return std::make_shared<ColorRangeIntervalSliderSettings>(*this); }
    QJsonObject toJson() const {
        QJsonObject o;
        o["minValue"] = minValue_;
        o["maxValue"] = maxValue_;
        return o;
    }
    static ColorRangeIntervalSliderSettingsPtr fromJson(const QJsonObject& o, double defaultMin = 0.0, double defaultMax = 0.0) {
        const QJsonValue mn = o.value("minValue"), mx = o.value("maxValue");
        return std::make_shared<ColorRangeIntervalSliderSettings>(mn.isDouble() ? mn.toDouble() : defaultMin,
                                                                  mx.isDouble() ? mx.toDouble() : defaultMax);
    }

private:
    double minValue_ = 0.0;
    double maxValue_ = 0.0;
};

}  // namespace fr
