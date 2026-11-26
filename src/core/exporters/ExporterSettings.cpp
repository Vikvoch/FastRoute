// Implementations of the exporter settings classes (KmlLineStyle, KmlMarkerStyle, KmlReplayTail, KmlProperties,
// KmlMultipleFileExporterProperties, ExportRouteDataSettings) incl. FastRoute JSON persistence.
#include "core/RouteLineSettings.h"
#include "core/exporters/ExportRouteDataSettings.h"
#include "core/exporters/KmlMultipleFileExporterProperties.h"
#include "core/exporters/KmlProperties.h"
#include "core/routeproperties/SelectableRoutePropertyType.h"

#include <QJsonArray>

namespace fr::exporters {

namespace {
QJsonValue colorToJson(const QColor& c) { return static_cast<qint64>(static_cast<uint32_t>(colorToArgb(c))); }
QColor colorFromJson(const QJsonValue& v, const QColor& def) {
    if (!v.isDouble()) return def;
    return colorFromArgbInt(static_cast<int32_t>(static_cast<uint32_t>(v.toInteger())));
}
QJsonValue timeSpanToJson(const TimeSpan& t) { return static_cast<qint64>(t.ticks()); }
TimeSpan timeSpanFromJson(const QJsonValue& v, const TimeSpan& def) { return v.isDouble() ? TimeSpan(v.toInteger()) : def; }

QJsonArray tailsToJson(const std::vector<KmlReplayTailPtr>& tails) {
    QJsonArray a;
    for (const auto& t : tails) a.append(t->toJson());
    return a;
}
std::vector<KmlReplayTailPtr> tailsFromJson(const QJsonValue& v, const std::vector<KmlReplayTailPtr>& def) {
    if (!v.isArray()) return def;
    std::vector<KmlReplayTailPtr> tails;
    for (const auto& e : v.toArray()) tails.push_back(KmlReplayTail::fromJson(e.toObject()));
    return tails;
}
std::vector<KmlReplayTailPtr> defaultTails() {
    auto t = std::make_shared<KmlReplayTail>();
    t->setStartVisible(TimeSpan(0));
    t->setEndVisible(TimeSpan(0, 0, 60));
    return {t};
}
}  // namespace

QString kmlColorString(const QColor& c) {
    auto hex = [](int v) { return QString("%1").arg(v, 2, 16, QChar('0')).toUpper(); };
    return hex(c.alpha()) + hex(c.blue()) + hex(c.green()) + hex(c.red());
}

// ---------------------------------------------------------------- KmlLineStyle / KmlMarkerStyle
QJsonObject KmlLineStyle::toJson() const { return QJsonObject{{"color", colorToJson(color_)}, {"width", width_}}; }
KmlLineStylePtr KmlLineStyle::fromJson(const QJsonObject& o) {
    auto s = std::make_shared<KmlLineStyle>();
    s->color_ = colorFromJson(o.value("color"), s->color_);
    s->width_ = o.value("width").toDouble(s->width_);
    return s;
}

QJsonObject KmlMarkerStyle::toJson() const { return QJsonObject{{"color", colorToJson(color_)}, {"size", size_}}; }
KmlMarkerStylePtr KmlMarkerStyle::fromJson(const QJsonObject& o) {
    auto s = std::make_shared<KmlMarkerStyle>();
    s->color_ = colorFromJson(o.value("color"), s->color_);
    s->size_ = o.value("size").toDouble(s->size_);
    return s;
}

// ---------------------------------------------------------------- KmlReplayTail
QJsonObject KmlReplayTail::toJson() const {
    QJsonObject o;
    o["startVisible"] = startVisible_ ? timeSpanToJson(*startVisible_) : QJsonValue();
    o["endVisible"] = endVisible_ ? timeSpanToJson(*endVisible_) : QJsonValue();
    o["routeLineStyle"] = routeLineStyle_ ? QJsonValue(routeLineStyle_->toJson()) : QJsonValue();
    return o;
}
KmlReplayTailPtr KmlReplayTail::fromJson(const QJsonObject& o) {
    auto t = std::make_shared<KmlReplayTail>();
    if (o.value("startVisible").isDouble()) t->startVisible_ = TimeSpan(o.value("startVisible").toInteger());
    if (o.value("endVisible").isDouble()) t->endVisible_ = TimeSpan(o.value("endVisible").toInteger());
    if (o.value("routeLineStyle").isObject()) t->routeLineStyle_ = KmlLineStyle::fromJson(o.value("routeLineStyle").toObject());
    return t;
}

// ---------------------------------------------------------------- KmlProperties
KmlProperties::KmlProperties()
    : routeLineStyle_(std::make_shared<KmlLineStyle>()), replayMarkerStyle_(std::make_shared<KmlMarkerStyle>()), replayTails_(defaultTails()) {}

KmlProperties::KmlProperties(const RouteLineSettings& rls) : KmlProperties() {
    routeLineStyle_->setColor(rls.monochromeColor());
    routeLineStyle_->setWidth(rls.monochromeWidth());
    replayMarkerStyle_->setColor(rls.monochromeColor());
    replayMarkerStyle_->setSize(replayMarkerSizeFactor * rls.monochromeWidth());
}

KmlPropertiesPtr KmlProperties::clone() const {
    auto p = std::make_shared<KmlProperties>();
    p->mapType_ = mapType_;
    p->routeType_ = routeType_;
    p->replayType_ = replayType_;
    p->routeLineStyle_ = routeLineStyle_->clone();
    p->replayMarkerStyle_ = replayMarkerStyle_->clone();
    p->replayTimeInterval_ = replayTimeInterval_;
    p->replayTails_.clear();
    p->routeAdaptionStyle_ = routeAdaptionStyle_;
    for (const auto& t : replayTails_) p->replayTails_.push_back(t->clone());
    return p;
}

QJsonObject KmlProperties::toJson() const {
    QJsonObject o;
    o["mapType"] = static_cast<int>(mapType_);
    o["routeType"] = static_cast<int>(routeType_);
    o["replayType"] = static_cast<int>(replayType_);
    o["routeLineStyle"] = routeLineStyle_->toJson();
    o["replayMarkerStyle"] = replayMarkerStyle_->toJson();
    o["replayTimeInterval"] = timeSpanToJson(replayTimeInterval_);
    o["replayTails"] = tailsToJson(replayTails_);
    o["routeAdaptionStyle"] = static_cast<int>(routeAdaptionStyle_);
    return o;
}

KmlPropertiesPtr KmlProperties::fromJson(const QJsonObject& o) {
    auto p = std::make_shared<KmlProperties>();
    p->mapType_ = static_cast<KmlExportMapType>(o.value("mapType").toInt(static_cast<int>(p->mapType_)));
    p->routeType_ = static_cast<KmlExportRouteType>(o.value("routeType").toInt(static_cast<int>(p->routeType_)));
    p->replayType_ = static_cast<KmlExportReplayType>(o.value("replayType").toInt(static_cast<int>(p->replayType_)));
    if (o.value("routeLineStyle").isObject()) p->routeLineStyle_ = KmlLineStyle::fromJson(o.value("routeLineStyle").toObject());
    if (o.value("replayMarkerStyle").isObject()) p->replayMarkerStyle_ = KmlMarkerStyle::fromJson(o.value("replayMarkerStyle").toObject());
    p->replayTimeInterval_ = timeSpanFromJson(o.value("replayTimeInterval"), p->replayTimeInterval_);
    p->replayTails_ = tailsFromJson(o.value("replayTails"), p->replayTails_);
    p->routeAdaptionStyle_ = static_cast<KmlRouteAdaptationStyle>(o.value("routeAdaptionStyle").toInt(static_cast<int>(p->routeAdaptionStyle_)));
    return p;
}

// ---------------------------------------------------------------- KmlMultipleFileExporterProperties
KmlMultipleFileExporterProperties::KmlMultipleFileExporterProperties()
    : colors_{colorFromArgb(160, QColor(255, 0, 0)),   colorFromArgb(160, QColor(0, 0, 255)),  colorFromArgb(160, QColor(0, 100, 0)),
              colorFromArgb(160, QColor(128, 0, 128)), colorFromArgb(160, QColor(255, 140, 0)), colorFromArgb(160, QColor(0, 255, 255)),
              colorFromArgb(160, QColor(0, 255, 0)),   colorFromArgb(160, QColor(210, 105, 30))},
      replayTails_(defaultTails()) {}

KmlMultipleFileExporterPropertiesPtr KmlMultipleFileExporterProperties::clone() const {
    auto p = std::make_shared<KmlMultipleFileExporterProperties>(*this);
    p->replayTails_.clear();
    for (const auto& t : replayTails_) p->replayTails_.push_back(t->clone());
    return p;
}

QJsonObject KmlMultipleFileExporterProperties::toJson() const {
    QJsonObject o;
    o["includeRoutes"] = includeRoutes_;
    o["includeReplay"] = includeReplay_;
    o["massStart"] = massStart_;
    o["compactRouteSegments"] = compactRouteSegments_;
    QJsonArray colors;
    for (const auto& c : colors_) colors.append(colorToJson(c));
    o["colors"] = colors;
    o["replayTimeInterval"] = timeSpanToJson(replayTimeInterval_);
    o["replayTails"] = tailsToJson(replayTails_);
    o["routeLineWidth"] = routeLineWidth_;
    o["replayRestartAfterEachLap"] = replayRestartAfterEachLap_;
    return o;
}

KmlMultipleFileExporterPropertiesPtr KmlMultipleFileExporterProperties::fromJson(const QJsonObject& o) {
    auto p = std::make_shared<KmlMultipleFileExporterProperties>();
    p->includeRoutes_ = o.value("includeRoutes").toBool(p->includeRoutes_);
    p->includeReplay_ = o.value("includeReplay").toBool(p->includeReplay_);
    p->massStart_ = o.value("massStart").toBool(p->massStart_);
    p->compactRouteSegments_ = o.value("compactRouteSegments").toBool(p->compactRouteSegments_);
    if (o.value("colors").isArray()) {
        p->colors_.clear();
        for (const auto& c : o.value("colors").toArray()) p->colors_.push_back(colorFromJson(c, QColor(255, 0, 0, 160)));
    }
    p->replayTimeInterval_ = timeSpanFromJson(o.value("replayTimeInterval"), p->replayTimeInterval_);
    p->replayTails_ = tailsFromJson(o.value("replayTails"), p->replayTails_);
    p->routeLineWidth_ = o.value("routeLineWidth").toDouble(p->routeLineWidth_);
    p->replayRestartAfterEachLap_ = o.value("replayRestartAfterEachLap").toBool(p->replayRestartAfterEachLap_);
    return p;
}

// ---------------------------------------------------------------- ExportRouteDataSettings
SelectableRoutePropertyTypeNameCollection ExportRouteDataSettings::availableRoutePropertyTypes() {
    static const char* selected[] = {"Time",       "Longitude",  "Latitude",  "ElapsedTimeFromStart", "CircleTimeBackward", "CircleTimeForward",
                                     "RouteDistanceFromStart", "Pace", "Speed", "HeartRate", "Altitude", "DirectionDeviationToNextLap",
                                     "Direction",  "Inclination", "AscentFromStart", "DescentFromStart", "ImageX", "ImageY"};
    static const char* notSelected[] = {"LapNumber", "ElapsedTime", "RouteDistance", "StraightLineDistance", "StraightLineDistanceFromStart",
                                        "RouteToStraightLine", "RouteToStraightLineFromStart", "AverageStraightLinePace",
                                        "AverageStraightLinePaceFromStart", "AverageRoutePace", "AverageRoutePaceFromStart",
                                        "AverageStraightLineSpeed", "AverageStraightLineSpeedFromStart", "AverageRouteSpeed",
                                        "AverageRouteSpeedFromStart", "AverageHeartRate", "AverageHeartRateFromStart", "MinHeartRate",
                                        "MinHeartRateFromStart", "MaxHeartRate", "MaxHeartRateFromStart", "AltitudeDifference",
                                        "AltitudeDifferenceFromStart", "Ascent", "Descent", "AverageInclination", "AverageInclinationFromStart",
                                        "AverageDirectionDeviationToNextLap", "AverageDirectionDeviationToNextLapFromStart", "Location",
                                        "MapReadingState", "MapReadingDuration", "AveragePaceWhenReadingMap", "AveragePaceWhenReadingMapFromStart",
                                        "AveragePaceWhenNotReadingMap", "AveragePaceWhenNotReadingMapFromStart", "PreviousMapReadingEnd",
                                        "NextMapReadingStart"};
    SelectableRoutePropertyTypeNameCollection c;
    for (const char* n : selected) c.push_back({QString::fromLatin1(n), true});
    for (const char* n : notSelected) c.push_back({QString::fromLatin1(n), false});
    return c;
}

SelectableRoutePropertyTypeNameCollection& ExportRouteDataSettings::routePropertyTypes() {
    const auto available = availableRoutePropertyTypes();
    if (!routePropertyTypes_) {
        routePropertyTypes_ = available;
    } else if (routePropertyTypes_->size() < available.size()) {
        for (const auto& t : available)
            if (!rp::containsRoutePropertyType(*routePropertyTypes_, t.routePropertyType)) routePropertyTypes_->push_back(t);
    }
    return *routePropertyTypes_;
}

QJsonObject ExportRouteDataSettings::toJson() const {
    QJsonObject o;
    o["zeroTime"] = static_cast<qint64>(zeroTime_.ticks());
    o["zeroTimeKind"] = static_cast<int>(zeroTime_.kind());
    o["samplingInterval"] = timeSpanToJson(samplingInterval_);
    o["includedAttributes"] = static_cast<int>(includedAttributes_);
    if (routePropertyTypes_) {
        QJsonArray a;
        for (const auto& t : *routePropertyTypes_) a.append(QJsonObject{{"type", t.routePropertyType}, {"selected", t.selected}});
        o["routePropertyTypes"] = a;
    }
    return o;
}

ExportRouteDataSettingsPtr ExportRouteDataSettings::fromJson(const QJsonObject& o) {
    auto s = std::make_shared<ExportRouteDataSettings>();
    if (o.value("zeroTime").isDouble())
        s->zeroTime_ = DateTime(o.value("zeroTime").toInteger(), static_cast<DateTimeKind>(o.value("zeroTimeKind").toInt(1)));
    s->samplingInterval_ = timeSpanFromJson(o.value("samplingInterval"), s->samplingInterval_);
    s->includedAttributes_ = static_cast<RouteDataExportAttributes>(o.value("includedAttributes").toInt(0));
    if (o.value("routePropertyTypes").isArray()) {
        SelectableRoutePropertyTypeNameCollection c;
        for (const auto& e : o.value("routePropertyTypes").toArray()) {
            const QJsonObject eo = e.toObject();
            const QString type = eo.value("type").toString();
            if (!rp::RoutePropertyTypes::exists(type)) continue;  // FastRoute: skip unknown types
            c.push_back({type, eo.value("selected").toBool()});
        }
        s->routePropertyTypes_ = c;
    }
    return s;
}

}  // namespace fr::exporters
