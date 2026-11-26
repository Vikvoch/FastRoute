// FastRoute addition (not in the original QuickRoute): KML / KMZ track importer.
#include "core/importers/ActivityImportUtil.h"
#include "core/importers/KmlImporter.h"

#include <QRegularExpression>
#include <QXmlStreamReader>

#include <algorithm>
#include <cmath>
#include <map>

#ifdef FR_HAVE_MINIZ
#include <miniz.h>
#endif

namespace fr::importers {

namespace {

struct KmlPoint {
    std::optional<DateTime> time;
    double longitude = 0.0;
    double latitude = 0.0;
    std::optional<double> altitude;
};

// "lon,lat[,alt]" (coordinates) or "lon lat [alt]" (gx:coord).
std::optional<KmlPoint> parseCoordinateTuple(const QString& text, QChar separator) {
    const QStringList parts = text.trimmed().split(separator, Qt::SkipEmptyParts);
    if (parts.size() < 2) return std::nullopt;
    const auto lon = ActivityImportUtil::parseDouble(parts[0]);
    const auto lat = ActivityImportUtil::parseDouble(parts[1]);
    if (!lon || !lat) return std::nullopt;
    KmlPoint p;
    p.longitude = *lon;
    p.latitude = *lat;
    if (parts.size() >= 3) p.altitude = ActivityImportUtil::parseDouble(parts[2]);
    return p;
}

// <coordinates> content: whitespace separated "lon,lat[,alt]" tuples.
std::vector<KmlPoint> parseCoordinates(const QString& text) {
    std::vector<KmlPoint> points;
    static const QRegularExpression whitespace(QStringLiteral("\\s+"));
    // Some writers put spaces after the commas; normalise them first.
    QString normalized = text;
    normalized.replace(QRegularExpression(QStringLiteral("\\s*,\\s*")), QStringLiteral(","));
    for (const QString& tuple : normalized.split(whitespace, Qt::SkipEmptyParts)) {
        if (auto p = parseCoordinateTuple(tuple, QLatin1Char(','))) points.push_back(*p);
    }
    return points;
}

bool isHeartRateArrayName(const QString& name) {
    const QString n = name.toLower();
    return n.contains(QStringLiteral("heart")) || n == QStringLiteral("hr") || n == QStringLiteral("bpm");
}

struct KmlTrack {
    std::vector<KmlPoint> points;
    std::vector<std::optional<double>> heartRates;
};

// Reads a <gx:Track> (or KML 2.3 <Track>) element; the reader is positioned at its start element.
KmlTrack readTrack(QXmlStreamReader& xml) {
    QStringList whens, coords;
    std::map<QString, QStringList> arrays;
    QString currentArray;
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isEndElement()) {
            if (xml.name() == u"Track") break;
            if (xml.name() == u"SimpleArrayData") currentArray.clear();
            continue;
        }
        if (!xml.isStartElement()) continue;
        const auto name = xml.name();
        if (name == u"when") {
            whens << xml.readElementText(QXmlStreamReader::IncludeChildElements);
        } else if (name == u"coord") {
            coords << xml.readElementText(QXmlStreamReader::IncludeChildElements);
        } else if (name == u"SimpleArrayData") {
            currentArray = xml.attributes().value(QStringLiteral("name")).toString();
        } else if (name == u"value" && !currentArray.isEmpty()) {
            arrays[currentArray] << xml.readElementText(QXmlStreamReader::IncludeChildElements);
        }
    }
    const QStringList* hrValues = nullptr;
    for (const auto& [arrayName, values] : arrays)
        if (isHeartRateArrayName(arrayName)) {
            hrValues = &values;
            break;
        }

    KmlTrack track;
    const qsizetype count = std::min(whens.size(), coords.size());
    for (qsizetype i = 0; i < count; i++) {
        auto p = parseCoordinateTuple(coords[i], QLatin1Char(' '));
        if (!p) continue;
        p->time = ActivityImportUtil::parseXmlDateTime(whens[i]);
        track.points.push_back(*p);
        std::optional<double> hr;
        if (hrValues && i < hrValues->size()) {
            hr = ActivityImportUtil::parseDouble((*hrValues)[i]);
            if (hr && *hr <= 0.0) hr.reset();
        }
        track.heartRates.push_back(hr);
    }
    return track;
}

struct LineStringData {
    std::vector<KmlPoint> points;
    std::optional<DateTime> begin, end;
};

struct PointPlacemark {
    KmlPoint point;
    int folderId = 0;
    int order = 0;
};

// Approximate distance in metres (equirectangular), only used to distribute times along a LineString.
double approximateDistance(const KmlPoint& a, const KmlPoint& b) {
    const double rad = M_PI / 180.0;
    const double x = (b.longitude - a.longitude) * rad * std::cos((a.latitude + b.latitude) / 2.0 * rad);
    const double y = (b.latitude - a.latitude) * rad;
    return std::sqrt(x * x + y * y) * LongLat::EarthRadius;
}

}  // namespace

ParsedActivity KmlImporter::parseKml(const QByteArray& data) {
    ParsedActivity result;
    QXmlStreamReader xml(data);

    std::vector<KmlTrack> tracks;
    std::vector<PointPlacemark> pointPlacemarks;
    std::vector<LineStringData> lineStrings;
    int untimedPoints = 0;

    // Placemark state
    bool inPlacemark = false;
    std::optional<DateTime> placemarkTime, placemarkBegin, placemarkEnd;
    std::vector<std::vector<KmlPoint>> placemarkLineStrings;
    std::vector<KmlPoint> placemarkPoints;
    std::vector<int> folderStack{0};
    int folderCounter = 0;
    int pointOrder = 0;

    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement()) {
            const auto name = xml.name();
            if (name == u"Track") {
                tracks.push_back(readTrack(xml));
            } else if (name == u"Folder" || name == u"Document") {
                folderStack.push_back(++folderCounter);
            } else if (name == u"Placemark") {
                inPlacemark = true;
                placemarkTime.reset();
                placemarkBegin.reset();
                placemarkEnd.reset();
                placemarkLineStrings.clear();
                placemarkPoints.clear();
            } else if (inPlacemark && name == u"when") {
                // TimeStamp/when (gx:Track whens are consumed by readTrack)
                placemarkTime = ActivityImportUtil::parseXmlDateTime(xml.readElementText(QXmlStreamReader::IncludeChildElements));
            } else if (inPlacemark && name == u"begin") {
                placemarkBegin = ActivityImportUtil::parseXmlDateTime(xml.readElementText(QXmlStreamReader::IncludeChildElements));
            } else if (inPlacemark && name == u"end") {
                placemarkEnd = ActivityImportUtil::parseXmlDateTime(xml.readElementText(QXmlStreamReader::IncludeChildElements));
            } else if (name == u"LineString") {
                while (!xml.atEnd()) {
                    xml.readNext();
                    if (xml.isEndElement() && xml.name() == u"LineString") break;
                    if (xml.isStartElement() && xml.name() == u"coordinates")
                        placemarkLineStrings.push_back(parseCoordinates(xml.readElementText(QXmlStreamReader::IncludeChildElements)));
                }
            } else if (name == u"Point") {
                while (!xml.atEnd()) {
                    xml.readNext();
                    if (xml.isEndElement() && xml.name() == u"Point") break;
                    if (xml.isStartElement() && xml.name() == u"coordinates") {
                        const auto pts = parseCoordinates(xml.readElementText(QXmlStreamReader::IncludeChildElements));
                        if (!pts.empty()) placemarkPoints.push_back(pts.front());
                    }
                }
            }
        } else if (xml.isEndElement()) {
            const auto name = xml.name();
            if ((name == u"Folder" || name == u"Document") && folderStack.size() > 1) {
                folderStack.pop_back();
            } else if (name == u"Placemark" && inPlacemark) {
                inPlacemark = false;
                const std::optional<DateTime> pointTime = placemarkTime ? placemarkTime : placemarkBegin;
                for (auto p : placemarkPoints) {
                    if (pointTime) {
                        p.time = pointTime;
                        pointPlacemarks.push_back({p, folderStack.back(), pointOrder++});
                    } else {
                        untimedPoints++;
                    }
                }
                for (auto& ls : placemarkLineStrings) {
                    if (ls.empty()) continue;
                    LineStringData d;
                    d.points = std::move(ls);
                    d.begin = placemarkBegin;
                    d.end = placemarkEnd;
                    lineStrings.push_back(std::move(d));
                }
            }
        }
    }
    if (xml.hasError() && tracks.empty() && pointPlacemarks.empty() && lineStrings.empty()) {
        result.errorMessage = QStringLiteral("The file is not a valid KML file: %1").arg(xml.errorString());
        return result;
    }

    // Total number of points in the file (for NoWaypoints / NoWaypointTimes).
    int totalPoints = untimedPoints + static_cast<int>(pointPlacemarks.size());
    for (const auto& t : tracks) totalPoints += static_cast<int>(t.points.size());
    for (const auto& l : lineStrings) totalPoints += static_cast<int>(l.points.size());
    result.waypointCount = totalPoints;

    // 1. gx:Track / gx:MultiTrack: one segment per track.
    for (const auto& track : tracks) {
        auto segment = std::make_shared<RouteSegment>();
        for (size_t i = 0; i < track.points.size(); i++) {
            const auto& p = track.points[i];
            if (!p.time) continue;
            auto w = std::make_shared<Waypoint>(p.time->toUniversalTime(), LongLat(p.longitude, p.latitude), p.altitude,
                                                track.heartRates[i], std::nullopt);
            if (ParsedActivity::appendWaypoint(*segment, w)) result.timedWaypointCount++;
        }
        if (!segment->waypoints().empty()) result.segments.push_back(segment);
    }
    if (result.timedWaypointCount > 0) return result;
    result.segments.clear();

    // 2. Point placemarks with TimeStamp: one segment per folder, sorted by time.
    if (!pointPlacemarks.empty()) {
        std::map<int, std::vector<PointPlacemark>> byFolder;
        for (const auto& pp : pointPlacemarks) byFolder[pp.folderId].push_back(pp);
        std::vector<std::vector<PointPlacemark>> groups;
        for (auto& [id, group] : byFolder) {
            std::stable_sort(group.begin(), group.end(),
                             [](const PointPlacemark& a, const PointPlacemark& b) { return *a.point.time < *b.point.time; });
            groups.push_back(std::move(group));
        }
        std::sort(groups.begin(), groups.end(), [](const auto& a, const auto& b) { return *a.front().point.time < *b.front().point.time; });
        for (const auto& group : groups) {
            auto segment = std::make_shared<RouteSegment>();
            for (const auto& pp : group) {
                auto w = std::make_shared<Waypoint>(pp.point.time->toUniversalTime(), LongLat(pp.point.longitude, pp.point.latitude),
                                                    pp.point.altitude, std::nullopt, std::nullopt);
                if (ParsedActivity::appendWaypoint(*segment, w)) result.timedWaypointCount++;
            }
            if (!segment->waypoints().empty()) result.segments.push_back(segment);
        }
        if (result.timedWaypointCount > 0) return result;
        result.segments.clear();
    }

    // 3. LineStrings in placemarks with a TimeSpan (begin and end): times are distributed along the line
    //    proportionally to the distance (constant speed).
    for (const auto& ls : lineStrings) {
        if (!ls.begin || !ls.end || !(*ls.begin < *ls.end)) continue;
        std::vector<double> cumulative{0.0};
        for (size_t i = 1; i < ls.points.size(); i++) cumulative.push_back(cumulative.back() + approximateDistance(ls.points[i - 1], ls.points[i]));
        const double total = cumulative.back();
        const DateTime begin = ls.begin->toUniversalTime();
        const TimeSpan duration = ls.end->toUniversalTime() - begin;
        auto segment = std::make_shared<RouteSegment>();
        for (size_t i = 0; i < ls.points.size(); i++) {
            const double fraction = total > 0.0 ? cumulative[i] / total
                                                : (ls.points.size() > 1 ? static_cast<double>(i) / (ls.points.size() - 1) : 0.0);
            const DateTime t = begin.addTicks(static_cast<int64_t>(std::llround(fraction * static_cast<double>(duration.ticks()))));
            const auto& p = ls.points[i];
            auto w = std::make_shared<Waypoint>(t, LongLat(p.longitude, p.latitude), p.altitude, std::nullopt, std::nullopt);
            if (ParsedActivity::appendWaypoint(*segment, w)) result.timedWaypointCount++;
        }
        if (!segment->waypoints().empty()) result.segments.push_back(segment);
    }
    if (result.timedWaypointCount > 0) return result;
    result.segments.clear();

    if (totalPoints == 0)
        result.errorMessage = QStringLiteral("The KML file does not contain any track.");
    else
        result.errorMessage = QStringLiteral(
            "The KML file does not contain any times. QuickRoute needs a track with a time for each position "
            "(e.g. a gx:Track with <when> elements, or placemarks with time stamps).");
    return result;
}

QByteArray KmlImporter::extractKmlFromKmz(const QByteArray& kmzData) {
#ifndef FR_HAVE_MINIZ
    Q_UNUSED(kmzData);
    throw Exception(QStringLiteral("KMZ files are not supported (FastRoute was built without miniz)."));
#else
    mz_zip_archive zip{};
    if (!mz_zip_reader_init_mem(&zip, kmzData.constData(), static_cast<size_t>(kmzData.size()), 0))
        throw Exception(QStringLiteral("The KMZ file is not a valid zip archive."));
    int bestIndex = -1;
    int bestScore = -1;
    const mz_uint count = mz_zip_reader_get_num_files(&zip);
    for (mz_uint i = 0; i < count; i++) {
        if (mz_zip_reader_is_file_a_directory(&zip, i)) continue;
        char nameBuffer[1024];
        mz_zip_reader_get_filename(&zip, i, nameBuffer, sizeof(nameBuffer));
        const QString name = QString::fromUtf8(nameBuffer);
        if (!name.endsWith(QStringLiteral(".kml"), Qt::CaseInsensitive)) continue;
        // Prefer doc.kml in the root, then any root .kml, then the first nested .kml.
        int score = 1;
        if (!name.contains(QLatin1Char('/'))) score = 2;
        if (name.compare(QStringLiteral("doc.kml"), Qt::CaseInsensitive) == 0) score = 3;
        if (score > bestScore) {
            bestScore = score;
            bestIndex = static_cast<int>(i);
        }
    }
    if (bestIndex < 0) {
        mz_zip_reader_end(&zip);
        throw Exception(QStringLiteral("The KMZ file does not contain a KML document."));
    }
    size_t size = 0;
    void* buffer = mz_zip_reader_extract_to_heap(&zip, static_cast<mz_uint>(bestIndex), &size, 0);
    mz_zip_reader_end(&zip);
    if (!buffer) throw Exception(QStringLiteral("Could not extract the KML document from the KMZ file."));
    QByteArray kml(static_cast<const char*>(buffer), static_cast<qsizetype>(size));
    mz_free(buffer);
    return kml;
#endif
}

bool KmlImporter::isZip(const QByteArray& data) { return data.startsWith(QByteArrayLiteral("PK\x03\x04")); }

ParsedActivity KmlImporter::parse(const QByteArray& data) {
    if (isZip(data)) {
        try {
            return parseKml(extractKmlFromKmz(data));
        } catch (const Exception& e) {
            ParsedActivity result;
            result.errorMessage = e.message();
            return result;
        }
    }
    return parseKml(data);
}

}  // namespace fr::importers
