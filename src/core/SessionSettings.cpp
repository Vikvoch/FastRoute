#include "core/SessionSettings.h"

#include "core/CircleDrawer.h"
#include "core/ColorRange.h"
#include "core/DiscAndCircleDrawer.h"
#include "core/DiscDrawer.h"
#include "core/Gradient.h"
#include "core/GradientColorEntry.h"
#include "core/SettingsJson.h"

#include <algorithm>
#include <cmath>

namespace fr {

namespace {
// System.Drawing known colors used by the defaults (note: .NET Green is 0,128,0).
const QColor kGreen(0, 128, 0);
const QColor kYellow(255, 255, 0);
const QColor kRed(255, 0, 0);
const QColor kBlue(0, 0, 255);
const QColor kBlack(0, 0, 0);
const QColor kWhite(255, 255, 255);
const QColor kDarkRed(139, 0, 0);
const QColor kBrown(165, 42, 42);

QColor a(int alpha, const QColor& c) { return colorFromArgb(alpha, c); }

RouteLineSettingsPtr createDefault(WaypointAttribute attribute, const Gradient::ColorStops& stops, double start, double end,
                                   const QColor& maskColor, double maskWidth) {
    auto gradient = std::make_shared<Gradient>(stops);
    auto rls = std::make_shared<RouteLineSettings>(std::make_shared<ColorRange>(gradient, start, end), 6.0, maskColor, maskWidth,
                                                   true, 0.0);
    rls->colorRange()->gradient()->setName(toString(attribute));
    // FastRoute: the adjust-route line is opaque red by default.
    rls->setMonochromeColor(QColor(255, 0, 0));
    rls->setMonochromeWidth(rls->width() + 2.0 * rls->maskWidth());
    return rls;
}

constexpr int kDefaultAlpha = 179;     // 70 % opacity
constexpr int kQuickRouteAlpha = 128;  // 50 %

// alpha: of the colors of the gradients; fully transparent colors stay so.
SessionSettings::RouteLineSettingsMap createRouteLineSettings(int alpha) {
    SessionSettings::RouteLineSettingsMap d;
    d[WaypointAttribute::Pace] = createDefault(WaypointAttribute::Pace,
                                               {{a(alpha, kGreen), 0.0}, {a(alpha, kYellow), 0.5}, {a(alpha, kRed), 1.0}}, 210.0,
                                               600.0, a(160, kBlack), 1.5);
    d[WaypointAttribute::Speed] = createDefault(WaypointAttribute::Speed,
                                                {{a(alpha, kRed), 0.0}, {a(alpha, kYellow), 0.5}, {a(alpha, kGreen), 1.0}}, 5.0, 20.0,
                                                a(160, kBlue), 1.5);
    d[WaypointAttribute::HeartRate] = createDefault(WaypointAttribute::HeartRate,
                                                    {{a(alpha, kGreen), 0.0}, {a(alpha, kYellow), 0.5}, {a(alpha, kRed), 1.0}}, 120.0,
                                                    190.0, a(160, kDarkRed), 1.5);
    d[WaypointAttribute::Altitude] = createDefault(
        WaypointAttribute::Altitude,
        {{a(alpha, kGreen), 0.0}, {a(alpha, kYellow), 1.0 / 3.0}, {a(alpha, kRed), 2.0 / 3.0}, {a(alpha, kBlue), 1.0}}, 0.0, 500.0,
        a(160, kBrown), 1.5);
    d[WaypointAttribute::DirectionDeviationToNextLap] = createDefault(
        WaypointAttribute::DirectionDeviationToNextLap, {{a(0, kWhite), 0.0}, {a(alpha, kYellow), 0.5}, {a(alpha, kRed), 1.0}}, 0.0,
        45.0, a(160, kBlack), 2.0);
    d[WaypointAttribute::MapReadingDuration] = createDefault(WaypointAttribute::MapReadingDuration,
                                                             {{a(0, kWhite), 0.0},
                                                              {colorFromArgb(alpha, 255, 128, 128), 0.0001},
                                                              {colorFromArgb(alpha, 255, 0, 0), 0.5},
                                                              {colorFromArgb(alpha, 128, 0, 0), 1.0}},
                                                             0.0, 10.0, a(160, kBlack), 2.0);
    return d;
}
}  // namespace

SessionSettings::SessionSettings()
    : smoothingIntervals_(createDefaultSmoothingIntervals()),
      routeLineSettingsCollection_(createDefaultRouteLineSettingsCollection()),
      markerDrawers_(createDefaultMarkerDrawers()) {}

SessionSettings::SmoothingIntervalMap& SessionSettings::smoothingIntervals() {
    if (!smoothingIntervals_) {
        smoothingIntervals_ = createDefaultSmoothingIntervals();
        (*smoothingIntervals_)[WaypointAttribute::Speed] = speedSmoothingInterval_;
        (*smoothingIntervals_)[WaypointAttribute::Pace] = speedSmoothingInterval_;
    }
    return *smoothingIntervals_;
}

const SessionSettings::SmoothingIntervalMap& SessionSettings::smoothingIntervals() const {
    return const_cast<SessionSettings*>(this)->smoothingIntervals();
}

SessionSettings::SmoothingIntervalMap SessionSettings::createDefaultSmoothingIntervals() {
    SmoothingIntervalMap d;
    d[WaypointAttribute::Speed] = Interval(0.0, 0.0);
    d[WaypointAttribute::Pace] = Interval(0.0, 0.0);
    d[WaypointAttribute::HeartRate] = Interval(0.0, 0.0);
    d[WaypointAttribute::Altitude] = Interval(-10.0, 10.0);
    d[WaypointAttribute::DirectionDeviationToNextLap] = Interval(-2.5, 2.5);
    d[WaypointAttribute::MapReadingDuration] = Interval(0.0, 0.0);
    return d;
}

SessionSettings::RouteLineSettingsMap SessionSettings::createDefaultRouteLineSettingsCollection() {
    return createRouteLineSettings(kDefaultAlpha);
}

void SessionSettings::replaceFaintDefaultColors() {
    const RouteLineSettingsMap faint = createRouteLineSettings(kQuickRouteAlpha);
    // The defaults of development builds between 0.2.0 and the next release; can be removed after it.
    const RouteLineSettingsMap solid = createRouteLineSettings(255);
    const RouteLineSettingsMap sixtyPercent = createRouteLineSettings(153);
    const RouteLineSettingsMap defaults = createDefaultRouteLineSettingsCollection();
    const auto sameColors = [](const Gradient& a, const Gradient& b) {
        return std::equal(a.colorEntries().begin(), a.colorEntries().end(), b.colorEntries().begin(), b.colorEntries().end(),
                          [](const GradientColorEntryPtr& x, const GradientColorEntryPtr& y) {
                              return x->color().rgba() == y->color().rgba() && std::abs(x->location() - y->location()) < 1e-6;
                          });
    };
    for (const auto& [attribute, rls] : routeLineSettingsCollection_) {
        // An opacity set by the user was chosen for the old colors.
        if (!rls || !faint.contains(attribute) || rls->alphaAdjustment() != 0.0) continue;
        const RouteLineSettings& to = *defaults.at(attribute);
        if (!rls->colorRange() || !rls->colorRange()->gradient()) continue;
        const Gradient& gradient = *rls->colorRange()->gradient();
        const bool wasSolid = sameColors(gradient, *solid.at(attribute)->colorRange()->gradient());
        if (!wasSolid && !sameColors(gradient, *faint.at(attribute)->colorRange()->gradient()) &&
            !sameColors(gradient, *sixtyPercent.at(attribute)->colorRange()->gradient()))
            continue;
        if (wasSolid && rls->maskColor().rgb() == to.maskColor().rgb()) rls->setMaskColor(to.maskColor());
        const GradientPtr replacement = to.colorRange()->gradient()->copy();
        replacement->setName(gradient.name());
        rls->colorRange()->setGradient(replacement);
    }
}

SessionSettings::MarkerDrawerMap SessionSettings::createDefaultMarkerDrawers() {
    MarkerDrawerMap d;
    d[MarkerType::Start] = std::make_shared<CircleDrawer>(colorFromArgb(192, 255, 0, 64), 12.0, 3.0);
    d[MarkerType::Lap] = std::make_shared<CircleDrawer>(colorFromArgb(192, 255, 0, 64), 12.0, 3.0);
    d[MarkerType::Stop] = std::make_shared<CircleDrawer>(colorFromArgb(192, 255, 0, 64), 12.0, 3.0);
    d[MarkerType::MouseHover] = std::make_shared<DiscAndCircleDrawer>(a(192, kRed), 4.0, a(192, kBlack), 6.0, 2.0);
    d[MarkerType::Handle] = std::make_shared<DiscDrawer>(a(192, kBlue), 6.0);
    d[MarkerType::ActiveHandle] = std::make_shared<DiscAndCircleDrawer>(a(192, kBlue), 6.0, a(192, kBlue), 12.0, 3.0);
    d[MarkerType::MovingActiveHandle] = std::make_shared<CircleDrawer>(a(192, kBlue), 12.0, 3.0);
    return d;
}

SessionSettingsPtr SessionSettings::copy() const {
    auto s = std::make_shared<SessionSettings>(*this);
    for (auto& [key, rls] : s->routeLineSettingsCollection_)
        if (rls) rls = rls->copy();
    for (auto& [key, drawer] : s->markerDrawers_)
        if (drawer) drawer = drawer->copy();
    return s;
}

QJsonObject SessionSettings::toJson() const {
    QJsonObject o;
    QJsonObject si;
    for (const auto& [attr, interval] : smoothingIntervals()) si[toString(attr)] = json::fromInterval(interval);
    o["smoothingIntervals"] = si;
    QJsonObject rlsc;
    for (const auto& [attr, rls] : routeLineSettingsCollection_)
        if (rls) rlsc[toString(attr)] = rls->toJson();
    o["routeLineSettingsCollection"] = rlsc;
    QJsonObject md;
    for (const auto& [type, drawer] : markerDrawers_)
        if (drawer) md[toString(type)] = drawer->toJson();
    o["markerDrawers"] = md;
    o["circleTimeRadius"] = circleTimeRadius_;
    return o;
}

SessionSettingsPtr SessionSettings::fromJson(const QJsonObject& o) {
    auto s = std::make_shared<SessionSettings>();  // defaults
    const QJsonObject si = o.value("smoothingIntervals").toObject();
    for (auto it = si.begin(); it != si.end(); ++it) {
        const auto attr = waypointAttributeFromString(it.key());
        if (!attr) continue;
        const Interval def = s->smoothingIntervals_->count(*attr) ? s->smoothingIntervals_->at(*attr) : Interval(0.0, 0.0);
        (*s->smoothingIntervals_)[*attr] = json::toInterval(it.value(), def);
    }
    const QJsonObject rlsc = o.value("routeLineSettingsCollection").toObject();
    for (auto it = rlsc.begin(); it != rlsc.end(); ++it) {
        const auto attr = waypointAttributeFromString(it.key());
        if (!attr) continue;
        auto rls = RouteLineSettings::fromJson(it.value().toObject());
        if (rls && rls->colorRange()) s->routeLineSettingsCollection_[*attr] = rls;
    }
    const QJsonObject md = o.value("markerDrawers").toObject();
    for (auto it = md.begin(); it != md.end(); ++it) {
        const auto type = markerTypeFromString(it.key());
        if (!type) continue;
        if (auto drawer = IMarkerDrawer::fromJson(it.value().toObject())) s->markerDrawers_[*type] = drawer;
    }
    s->circleTimeRadius_ = json::toDouble(o, "circleTimeRadius", 45.0);
    s->replaceFaintDefaultColors();
    return s;
}

}  // namespace fr
