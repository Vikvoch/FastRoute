// Port of QuickRoute.BusinessEntities.RouteLineSettings.
#pragma once

#include "core/Fwd.h"

#include <QColor>
#include <QJsonObject>

namespace fr {

class RouteLineSettings {
public:
    RouteLineSettings() = default;
    RouteLineSettings(const ColorRangePtr& colorRange, double width, const QColor& maskColor, double maskWidth, bool maskVisible,
                      double alphaAdjustment);

    const ColorRangePtr& colorRange() const { return colorRange_; }
    void setColorRange(const ColorRangePtr& v) { colorRange_ = v; }
    double width() const { return width_; }
    void setWidth(double v) { width_ = v; }
    const QColor& maskColor() const { return maskColor_; }
    void setMaskColor(const QColor& v) { maskColor_ = v; }
    double maskWidth() const { return maskWidth_; }
    void setMaskWidth(double v) { maskWidth_ = v; }
    bool maskVisible() const { return maskVisible_; }
    void setMaskVisible(bool v) { maskVisible_ = v; }
    double alphaAdjustment() const { return alphaAdjustment_; }
    void setAlphaAdjustment(double v);  // clamped to [-1, 1]
    double monochromeWidth() const { return monochromeWidth_; }
    void setMonochromeWidth(double v) { monochromeWidth_ = v; }
    const QColor& monochromeColor() const { return monochromeColor_; }
    void setMonochromeColor(const QColor& v) { monochromeColor_ = v; }

    // Values used by the original deserialiser when an old file lacks the monochrome members
    // (fewer than 7 serialized members): Color.FromArgb(160, Color.Red) and 3.0.
    static QColor legacyDefaultMonochromeColor() { return QColor(255, 0, 0, 160); }
    static constexpr double LegacyDefaultMonochromeWidth = 3.0;

    // FastRoute: the adjust-route line is opaque red unless the user picked a color. A color that QuickRoute
    // derived automatically (the gradient's end color, or the legacy default) is replaced by it.
    static QColor defaultMonochromeColor() { return QColor(255, 0, 0); }
    void replaceAutomaticMonochromeColor();

    // FastRoute: deep copy and JSON persistence.
    RouteLineSettingsPtr copy() const;
    QJsonObject toJson() const;
    static RouteLineSettingsPtr fromJson(const QJsonObject& o);

private:
    ColorRangePtr colorRange_;
    double width_ = 0.0;
    QColor maskColor_ = QColor(0, 0, 0, 0);  // Color.Empty
    double maskWidth_ = 0.0;
    bool maskVisible_ = false;
    double alphaAdjustment_ = 0.0;
    double monochromeWidth_ = 0.0;
    QColor monochromeColor_ = QColor(0, 0, 0, 0);  // Color.Empty
};

}  // namespace fr
