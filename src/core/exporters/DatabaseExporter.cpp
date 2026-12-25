#include "core/exporters/DatabaseExporter.h"

#include "core/AdjustedRoute.h"
#include "core/LapCollection.h"
#include "core/LapType.h"
#include "core/LinearAlgebraUtil.h"
#include "core/Map.h"
#include "core/Route.h"
#include "core/RouteSegment.h"
#include "core/Session.h"
#include "core/Transformation.h"
#include "core/Waypoint.h"
#include "core/exporters/GpxExporter.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QFileInfo>
#include <QImageReader>
#include <QImageWriter>
#include <QJsonArray>
#include <QJsonDocument>
#include <QPainter>
#include <QUrl>

#include <algorithm>
#include <cmath>

namespace fr::exporters {

namespace {

constexpr int kDisplaySize = 4096;
constexpr int kThumbSize = 480;
constexpr qsizetype kMaxMapBytes = 80 * 1024 * 1024;

QString tr(const char* s) { return QCoreApplication::translate("DatabaseExporter", s); }

double rounded(double v, double steps) { return std::round(v * steps) / steps; }

QJsonValue roundedOrNull(const std::optional<double>& v, double steps) {
    return v && std::isfinite(*v) ? QJsonValue(rounded(*v, steps)) : QJsonValue();
}

std::optional<double> attribute(const Waypoint& w, WaypointAttribute a) {
    const auto it = w.attributes().find(a);
    return it == w.attributes().end() ? std::nullopt : it->second;
}

double secondsBetween(const DateTime& from, const DateTime& to) { return to.subtract(from).totalSeconds(); }

QJsonObject georeference(const Session& session, const QSize& size) {
    const GeneralMatrix toRoute = session.calculateAverageTransformation()->transformationMatrix().inverse();
    QJsonArray corners;
    const double w = size.width(), h = size.height();
    for (const PointD& p : {PointD(0.0, 0.0), PointD(w, 0.0), PointD(w, h), PointD(0.0, h)}) {
        const LongLat position = LongLat::deproject(LinearAlgebraUtil::transform(p, toRoute), session.projectionOrigin());
        if (!std::isfinite(position.longitude()) || !std::isfinite(position.latitude())) throw Exception(tr("The map has no position. Adjust the route to the map first."));
        corners.append(QJsonArray{position.longitude(), position.latitude()});
    }
    return {{"width", size.width()}, {"height", size.height()}, {"corners", corners}};
}

// The part between two times, which belong to it. `t` counts from `start`.
QJsonObject routeOnMap(const Session& session, const DateTime& start, const std::optional<DateTime>& from, const std::optional<DateTime>& to) {
    const Route& route = *session.route();
    const auto included = [&](const DateTime& time) { return (!from || time >= *from) && (!to || time <= *to); };
    const bool hasHeartRate = route.containsWaypointAttribute(WaypointAttribute::HeartRate);
    const bool hasAltitude = route.containsWaypointAttribute(WaypointAttribute::Altitude);
    QJsonArray segments;
    for (size_t s = 0; s < route.segments().size(); s++) {
        QJsonArray t, x, y, hr, alt, speed;
        const auto& waypoints = route.segments()[s]->waypoints();
        for (size_t i = 0; i < waypoints.size(); i++) {
            const Waypoint& w = *waypoints[i];
            if (!included(w.time())) continue;
            const auto p = session.adjustedRoute()->getLocationFromParameterizedLocation(ParameterizedLocation(static_cast<int>(s), static_cast<double>(i)));
            if (!p || !std::isfinite(p->x) || !std::isfinite(p->y)) continue;
            t.append(rounded(secondsBetween(start, w.time()), 10.0));
            x.append(rounded(p->x, 10.0));
            y.append(rounded(p->y, 10.0));
            if (hasHeartRate) hr.append(roundedOrNull(w.heartRate(), 1.0));
            if (hasAltitude) alt.append(roundedOrNull(w.altitude(), 10.0));
            const auto kmh = attribute(w, WaypointAttribute::Speed);
            speed.append(roundedOrNull(kmh ? std::optional<double>(*kmh / 3.6) : std::nullopt, 100.0));
        }
        if (t.isEmpty()) continue;
        QJsonObject segment{{"t", t}, {"x", x}, {"y", y}, {"speed", speed}};
        if (hasHeartRate) segment["hr"] = hr;
        if (hasAltitude) segment["alt"] = alt;
        segments.append(segment);
    }
    QJsonArray laps;
    for (const LapPtr& lap : *session.laps())
        if (lap->lapType() == LapType::Lap && included(lap->time())) laps.append(rounded(secondsBetween(start, lap->time()), 10.0));
    return {{"version", 1}, {"startTime", start.toUniversalTime().toQDateTime().toString(Qt::ISODate)}, {"segments", segments}, {"laps", laps}};
}

DateTime startOf(const SessionPtr& s) { return s->route()->firstWaypoint()->time(); }
DateTime endOf(const SessionPtr& s) { return s->route()->lastWaypoint()->time(); }

// Two cuts at the same control are seldom at the same point: parts this close are joined by a straight line.
constexpr double kJoinSeconds = 60.0;

// The whole run, from the parts of arranged maps.
SessionPtr joined(const std::vector<DatabaseExporter::MapSource>& maps) {
    std::vector<RouteSegmentPtr> segments;
    auto laps = std::make_shared<LapCollection>();
    laps->add(std::make_shared<Lap>(startOf(maps.front().session), LapType::Start));
    std::optional<DateTime> last;
    for (const auto& m : maps) {
        if (m.from) laps->add(std::make_shared<Lap>(*m.from, LapType::Lap));  // cutting removed the split of the exchange
        bool firstOfMap = true;
        for (const RouteSegmentPtr& s : m.session->route()->segments()) {
            auto part = std::make_shared<RouteSegment>();
            for (const WaypointPtr& w : s->waypoints())
                if ((!m.from || w->time() >= *m.from) && (!m.to || w->time() <= *m.to) && (!last || w->time() > *last)) part->waypoints().push_back(std::make_shared<Waypoint>(*w));
            if (part->waypoints().empty()) continue;
            auto& points = part->waypoints();
            if (firstOfMap && last && secondsBetween(*last, points.front()->time()) <= kJoinSeconds) {
                auto& previous = segments.back()->waypoints();
                previous.insert(previous.end(), points.begin(), points.end());
            } else {
                segments.push_back(part);
            }
            firstOfMap = false;
            last = points.back()->time();
        }
        for (const LapPtr& lap : *m.session->laps())
            if (lap->lapType() == LapType::Lap && (!m.from || lap->time() > *m.from) && (!m.to || lap->time() < *m.to)) laps->add(lap->clone());
    }
    laps->add(std::make_shared<Lap>(*last, LapType::Stop));
    return std::make_shared<Session>(std::make_shared<Route>(segments), laps, maps.front().map->image().size(), maps.front().session->settings());
}

QJsonObject trackStatistics(const Route& route) {
    double climb = 0.0, heartBeats = 0.0, heartSeconds = 0.0;
    for (const auto& segment : route.segments()) {
        const auto& waypoints = segment->waypoints();
        for (size_t i = 1; i < waypoints.size(); i++) {
            const Waypoint &a = *waypoints[i - 1], &b = *waypoints[i];
            // The smoothed altitude, like the "Ascent" value in FastRoute.
            const auto from = attribute(a, WaypointAttribute::Altitude), to = attribute(b, WaypointAttribute::Altitude);
            if (from && to && *to > *from) climb += *to - *from;
            const double seconds = secondsBetween(a.time(), b.time());
            if (a.heartRate() && b.heartRate() && seconds > 0.0) {
                heartBeats += (*a.heartRate() + *b.heartRate()) / 2.0 * seconds;
                heartSeconds += seconds;
            }
        }
    }
    const Waypoint& last = *route.lastWaypoint();
    return {{"distanceM", roundedOrNull(attribute(last, WaypointAttribute::Distance), 1.0)},
            {"durationS", roundedOrNull(attribute(last, WaypointAttribute::ElapsedTime), 1.0)},
            {"climbM", route.containsWaypointAttribute(WaypointAttribute::Altitude) ? QJsonValue(rounded(climb, 1.0)) : QJsonValue()},
            {"avgHr", heartSeconds > 0.0 ? QJsonValue(rounded(heartBeats / heartSeconds, 1.0)) : QJsonValue()}};
}

// On white, because JPEG has no transparency.
QImage opaque(const QImage& image) {
    if (!image.hasAlphaChannel()) return image;
    QImage result(image.size(), QImage::Format_RGB32);
    result.fill(Qt::white);
    QPainter painter(&result);
    painter.drawImage(0, 0, image);
    return result;
}

QByteArray encode(const QImage& image, const char* format, int quality) {
    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly);
    QImageWriter writer(&buffer, format);
    writer.setQuality(quality);
    return writer.write(image) ? buffer.data() : QByteArray();
}

QImage fitted(const QImage& image, int size) {
    if (std::max(image.width(), image.height()) <= size) return image;
    return image.scaled(size, size, Qt::KeepAspectRatio, Qt::SmoothTransformation);
}

DatabaseExporter::File preview(const QString& kind, const QImage& image, int quality) {
    if (const QByteArray webp = encode(image, "webp", quality); !webp.isEmpty()) return {kind, QStringLiteral("image/webp"), kind + QStringLiteral(".webp"), webp};
    return {kind, QStringLiteral("image/jpeg"), kind + QStringLiteral(".jpg"), encode(image, "jpeg", quality)};
}

// The content type if a browser shows the file exactly like `image`; empty if it is cropped, turned or in
// another format.
QString contentTypeIfSame(const QByteArray& bytes, const QImage& image) {
    if (bytes.isEmpty() || bytes.size() > kMaxMapBytes) return QString();
    QBuffer buffer;
    buffer.setData(bytes);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    const QByteArray format = reader.format();
    if ((format != "jpeg" && format != "png" && format != "webp") || reader.transformation() != QImageIOHandler::TransformationNone) return QString();
    reader.setAllocationLimit(0);
    if (reader.size() != image.size()) return QString();
    const QImage decoded = reader.read();
    if (decoded.convertToFormat(QImage::Format_ARGB32_Premultiplied) != image.convertToFormat(QImage::Format_ARGB32_Premultiplied)) return QString();
    return QStringLiteral("image/") + QString::fromLatin1(format);
}

}  // namespace

DatabaseExporter::DatabaseExporter(const SessionPtr& session, const MapPtr& map, const database::EventInfo& event)
    : DatabaseExporter(std::vector<MapSource>{{session, map, event.mapFile, std::nullopt, std::nullopt}}, event) {}

std::vector<DatabaseExporter::MapSource> DatabaseExporter::arrange(std::vector<MapSource> maps) {
    if (maps.empty()) throw Exception(tr("The event needs a map and a route."));
    for (const MapSource& m : maps)
        if (m.map->image().isNull() || !m.session->route() || !m.session->route()->firstWaypoint()) throw Exception(tr("The event needs a map and a route."));
    std::stable_sort(maps.begin(), maps.end(), [](const MapSource& a, const MapSource& b) {
        const DateTime startA = startOf(a.session), startB = startOf(b.session);
        return startA != startB ? startA < startB : endOf(a.session) < endOf(b.session);
    });
    for (size_t i = 1; i < maps.size(); i++) {
        MapSource &previous = maps[i - 1], &m = maps[i];
        const DateTime begin = previous.from ? *previous.from : startOf(previous.session);
        if (secondsBetween(begin, startOf(m.session)) > 1.0) m.from = startOf(m.session);
        else if (secondsBetween(endOf(previous.session), endOf(m.session)) > 1.0 && endOf(previous.session) > begin) m.from = endOf(previous.session);
        else throw Exception(tr("Cut the route in the maps of the event, so that each has only the part run on it."));
        previous.to = m.from;
    }
    return maps;
}

bool DatabaseExporter::hasGap(const std::vector<MapSource>& arranged) {
    for (size_t i = 1; i < arranged.size(); i++)
        if (secondsBetween(endOf(arranged[i - 1].session), *arranged[i].from) > kJoinSeconds) return true;
    return false;
}

DatabaseExporter::DatabaseExporter(const std::vector<MapSource>& unordered, const database::EventInfo& event) {
    const std::vector<MapSource> maps = arrange(unordered);
    if (!event.date.isValid()) throw Exception(tr("The event has no date."));
    QJsonObject details = event.toJson();
    details.remove("maps");  // says how the files are linked on this computer
    const SessionPtr whole = maps.size() == 1 ? maps[0].session : joined(maps);
    const DateTime start = startOf(maps[0].session);
    // The website refuses anything else.
    if (const QUrl url(event.resultsUrl); !url.isValid() || (url.scheme() != QLatin1String("http") && url.scheme() != QLatin1String("https")))
        details["resultsUrl"] = QJsonValue();
    manifest_ = {{"eventId", event.uuid},
                 {"details", details},
                 {"stats", trackStatistics(*whole->route())},
                 {"georef", georeference(*maps[0].session, maps[0].map->image().size())}};
    QJsonArray extraMaps;
    for (size_t i = 0; i < maps.size(); i++) {
        const MapSource& m = maps[i];
        if (i > 0) extraMaps.append(QJsonObject{{"georef", georeference(*m.session, m.map->image().size())}});
        const QString number = i > 0 ? QLatin1Char(' ') + QString::number(i + 1) : QString();
        maps_.push_back({m.map->image(), m.map->rawData(), QJsonDocument(routeOnMap(*m.session, start, m.from, m.to)).toJson(QJsonDocument::Compact),
                         m.mapFile.isEmpty() ? QStringLiteral("map") + number : QFileInfo(m.mapFile).completeBaseName()});
    }
    if (!extraMaps.isEmpty()) manifest_["extraMaps"] = extraMaps;
    QBuffer gpx(&gpx_);
    gpx.open(QIODevice::WriteOnly);
    GpxExporter(whole, &gpx).exportGpx();
    routeName_ = event.routeFile.isEmpty() ? QStringLiteral("route") : QFileInfo(event.routeFile).completeBaseName();
}

DatabaseExporter::Upload DatabaseExporter::create() const {
    Upload upload;
    for (size_t i = 0; i < maps_.size(); i++) {
        const MapData& m = maps_[i];
        const auto add = [&upload, i](File file) {
            file.map = static_cast<int>(i);
            upload.files.push_back(std::move(file));
        };
        const QImage image = opaque(m.image);
        if (const QString type = contentTypeIfSame(m.originalBytes, m.image); !type.isEmpty()) {
            const QString suffix = type == QLatin1String("image/jpeg") ? QStringLiteral(".jpg") : QLatin1Char('.') + type.section(QLatin1Char('/'), 1);
            add({QStringLiteral("map"), type, m.name + suffix, m.originalBytes});
        } else {
            add({QStringLiteral("map"), QStringLiteral("image/jpeg"), m.name + QStringLiteral(".jpg"), encode(image, "jpeg", 93)});
        }
        const QImage display = fitted(image, kDisplaySize);
        add(preview(QStringLiteral("display"), display, 80));
        if (i == 0) {
            add(preview(QStringLiteral("thumb"), fitted(display, kThumbSize), 75));
            add({QStringLiteral("gpx"), QStringLiteral("application/gpx+xml"), routeName_ + QStringLiteral(".gpx"), gpx_});
        }
        add({QStringLiteral("route"), QStringLiteral("application/json"), QStringLiteral("route.json"), m.route});
    }

    QJsonArray files;
    for (const File& f : upload.files) {
        if (f.data.isEmpty()) throw Exception(tr("The map image could not be converted."));
        QJsonObject o{{"kind", f.kind},
                      {"contentType", f.contentType},
                      {"size", static_cast<qint64>(f.data.size())},
                      {"sha256", QString::fromLatin1(QCryptographicHash::hash(f.data, QCryptographicHash::Sha256).toHex())},
                      {"name", f.name.left(200)}};
        if (f.map > 0) o["map"] = f.map;
        files.append(o);
    }
    upload.manifest = manifest_;
    upload.manifest["files"] = files;
    return upload;
}

}  // namespace fr::exporters
