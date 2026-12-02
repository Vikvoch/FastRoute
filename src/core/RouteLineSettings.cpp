#include "core/RouteLineSettings.h"

#include "core/ColorRange.h"
#include "core/Gradient.h"
#include "core/SettingsJson.h"

#include <algorithm>

namespace fr {

RouteLineSettings::RouteLineSettings(const ColorRangePtr& colorRange, double width, const QColor& maskColor, double maskWidth,
                                     bool maskVisible, double alphaAdjustment)
    : colorRange_(colorRange), width_(width), maskColor_(maskColor), maskWidth_(maskWidth), maskVisible_(maskVisible) {
    setAlphaAdjustment(alphaAdjustment);
}

void RouteLineSettings::setAlphaAdjustment(double v) { alphaAdjustment_ = std::min(1.0, std::max(-1.0, v)); }

RouteLineSettingsPtr RouteLineSettings::copy() const {
    auto s = std::make_shared<RouteLineSettings>(*this);
    if (colorRange_) s->colorRange_ = colorRange_->copy();
    return s;
}

QJsonObject RouteLineSettings::toJson() const {
    QJsonObject o;
    if (colorRange_) o["colorRange"] = colorRange_->toJson();
    o["width"] = width_;
    o["maskColor"] = json::fromColor(maskColor_);
    o["maskWidth"] = maskWidth_;
    o["maskVisible"] = maskVisible_;
    o["alphaAdjustment"] = alphaAdjustment_;
    o["monochromeWidth"] = monochromeWidth_;
    o["monochromeColor"] = json::fromColor(monochromeColor_);
    return o;
}

RouteLineSettingsPtr RouteLineSettings::fromJson(const QJsonObject& o) {
    auto s = std::make_shared<RouteLineSettings>();
    s->colorRange_ = ColorRange::fromJson(o.value("colorRange").toObject());
    s->width_ = json::toDouble(o, "width", 0.0);
    s->maskColor_ = json::toColor(o.value("maskColor"), QColor(0, 0, 0, 0));
    s->maskWidth_ = json::toDouble(o, "maskWidth", 0.0);
    s->maskVisible_ = json::toBool(o, "maskVisible", false);
    s->setAlphaAdjustment(json::toDouble(o, "alphaAdjustment", 0.0));
    s->monochromeWidth_ = json::toDouble(o, "monochromeWidth", LegacyDefaultMonochromeWidth);
    s->monochromeColor_ = json::toColor(o.value("monochromeColor"), legacyDefaultMonochromeColor());
    s->replaceAutomaticMonochromeColor();
    return s;
}

void RouteLineSettings::replaceAutomaticMonochromeColor() {
    const auto same = [](const QColor& a, const QColor& b) { return a.rgba() == b.rgba(); };
    const bool automatic = same(monochromeColor_, legacyDefaultMonochromeColor()) || monochromeColor_.alpha() == 0 ||
                           (colorRange_ && colorRange_->gradient() && same(monochromeColor_, colorRange_->gradient()->getColor(1.0)));
    if (automatic) monochromeColor_ = defaultMonochromeColor();
}

}  // namespace fr
