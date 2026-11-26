// Port of QuickRoute.BusinessEntities.LapHistogramSettings.
#pragma once

#include "core/Fwd.h"

#include <QJsonObject>

namespace fr {

class LapHistogramSettings {
public:
    explicit LapHistogramSettings(double binWidth) : binWidth_(binWidth) {}

    double binWidth() const { return binWidth_; }
    void setBinWidth(double v) { binWidth_ = v; }

    LapHistogramSettingsPtr copy() const { return std::make_shared<LapHistogramSettings>(*this); }
    QJsonObject toJson() const {
        QJsonObject o;
        o["binWidth"] = binWidth_;
        return o;
    }
    static LapHistogramSettingsPtr fromJson(const QJsonObject& o, double defaultBinWidth = 0.0) {
        const QJsonValue v = o.value("binWidth");
        return std::make_shared<LapHistogramSettings>(v.isDouble() ? v.toDouble() : defaultBinWidth);
    }

private:
    double binWidth_ = 0.0;
};

}  // namespace fr
