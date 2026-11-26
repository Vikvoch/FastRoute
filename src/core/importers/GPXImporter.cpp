#include "core/importers/GPXImporter.h"

#include "core/Lap.h"
#include "core/LapCollection.h"
#include "core/Route.h"
#include "core/RouteSegment.h"
#include "core/Waypoint.h"
#include "core/importers/GPXUtil.h"
#include "core/importers/ImportResult.h"
#include "core/importers/PolarHRMImporter.h"
#include "core/importers/PolarProTrainerUtil.h"
#include "core/importers/RouteImporterUtil.h"
#include "core/importers/XmlNode.h"

#include <QFileInfo>

#include <map>

namespace fr::importers {

namespace {

const QString gpxNs = QStringLiteral("http://www.topografix.com/GPX/1/1");
const QString garminTrackPointExtensionsURI = QStringLiteral("http://www.garmin.com/xmlschemas/TrackPointExtension/v1");
// FastRoute: newer Garmin devices/applications write version 2 of the extension.
const QString garminTrackPointExtensionsV2URI = QStringLiteral("http://www.garmin.com/xmlschemas/TrackPointExtension/v2");
const QString sportTracksNs = QStringLiteral("urn:uuid:D0EB2ED5-49B6-44e3-B13C-CF15BE7DD7DD");
const QString mapReadingNs = QStringLiteral("http://www.matstroeng.se/quickroute/map-reading");

// The subset of the XmlSerializer-generated wptType that the importer uses.
struct WptType {
    double lat = 0.0;
    double lon = 0.0;
    std::optional<double> ele;       // ele / eleSpecified
    std::optional<DateTime> time;    // time / timeSpecified
    const XmlNode* extensions = nullptr;
};

WptType readWpt(const XmlNode& node) {
    WptType w;
    w.lat = RouteImporterUtil::parseDouble(node.attribute(QStringLiteral("lat"))).value_or(0.0);
    w.lon = RouteImporterUtil::parseDouble(node.attribute(QStringLiteral("lon"))).value_or(0.0);
    if (const XmlNode* ele = node.child(gpxNs, QStringLiteral("ele"))) w.ele = RouteImporterUtil::parseDouble(ele->innerText());
    if (const XmlNode* time = node.child(gpxNs, QStringLiteral("time"))) w.time = RouteImporterUtil::parseXmlDateTime(time->innerText().trimmed());
    w.extensions = node.child(gpxNs, QStringLiteral("extensions"));
    return w;
}

// wpt.extensions != null && wpt.extensions.Any[0].LocalName == "timerPaused"
bool isTimerPaused(const WptType& w) {
    // FastRoute: an empty <extensions/> element made the original throw a NullReferenceException.
    return w.extensions && !w.extensions->children.empty() && w.extensions->children.front()->localName == QLatin1String("timerPaused");
}

bool isElement(const XmlNode& e, const QString& qualifiedName, const QString& ns, const QString& local) {
    // The original compared the prefixed name ("st:activity"); FastRoute also accepts other prefixes bound to the
    // same namespace.
    return e.qualifiedName == qualifiedName || (e.namespaceUri == ns && e.localName == local);
}

}  // namespace

void GPXImporter::import() {
    importFromData(RouteImporterUtil::readAllBytes(fileName_));
}

void GPXImporter::importFromData(const QByteArray& fileData) {
    importResult_ = std::make_shared<ImportResult>();
    const bool isGpx10 = GPXUtil::getGPXVersionFromData(fileData) == GPXVersion::GPX10;
    raiseBeginWork();
    // The original converted GPX 1.0 files to temporary GPX 1.1 files and corrected Polar ProTrainer files into
    // another temporary file; FastRoute does the same in memory.
    const QByteArray data = isGpx10 ? GPXUtil::convertGPX10ToGPX11(fileData) : fileData;
    const XmlNodePtr root = XmlNode::parse(data);
    if (root->localName != QLatin1String("gpx") || root->namespaceUri != gpxNs)
        throw Exception(QStringLiteral("There is an error in the XML document: the root element is not a GPX 1.0 or 1.1 <gpx> element."));
    if (PolarProTrainerUtil::isPolarProTrainerGPX(*root)) PolarProTrainerUtil::correctPolarProTrainerGPX(*root);

    const XmlNode* gpxExtensions = root->child(gpxNs, QStringLiteral("extensions"));

    std::map<DateTime, double> heartRates;  // keyed by ticks (DateTime ordering ignores kind, like .NET)
    std::vector<DateTime> mapReadings;
    if (gpxExtensions) {
        for (const auto& element : gpxExtensions->children) {
            if (isElement(*element, QStringLiteral("st:activity"), sportTracksNs, QStringLiteral("activity"))) {
                // st:heartRateTrack/st:heartRate[@time and @bpm]
                for (const XmlNode* track : element->childElements(sportTracksNs, QStringLiteral("heartRateTrack"))) {
                    for (const XmlNode* hr : track->childElements(sportTracksNs, QStringLiteral("heartRate"))) {
                        if (!hr->hasAttribute(QStringLiteral("time")) || !hr->hasAttribute(QStringLiteral("bpm"))) continue;
                        const auto time = RouteImporterUtil::parseDateTimeToUtc(hr->attribute(QStringLiteral("time")));
                        const auto bpm = RouteImporterUtil::parseDouble(hr->attribute(QStringLiteral("bpm")));
                        if (time && bpm && !heartRates.contains(*time)) heartRates.emplace(*time, *bpm);
                    }
                }
            }
            if (isElement(*element, QStringLiteral("mr:map-reading"), mapReadingNs, QStringLiteral("map-reading"))) {
                const auto start = RouteImporterUtil::parseDateTimeToUtc(element->attribute(QStringLiteral("start")));
                const auto end = RouteImporterUtil::parseDateTimeToUtc(element->attribute(QStringLiteral("end")));
                if (start && end) {
                    mapReadings.push_back(*start);
                    mapReadings.push_back(*end);
                }
            }
        }
    }
    mapReadings = filterMapReadings(mapReadings);

    auto heartRateAt = [&heartRates](const std::optional<DateTime>& time) -> std::optional<double> {
        // XmlSerializer leaves an absent time at DateTime.MinValue, which may be looked up as well.
        const DateTime key = time.value_or(DateTime::minValue());
        const auto it = heartRates.find(key);
        if (it != heartRates.end()) return it->second;
        return std::nullopt;
    };

    int waypointCount = 0;        // num
    int timedWaypointCount = 0;   // num2
    std::vector<RouteSegmentPtr> routeSegments;
    for (const XmlNode* trk : root->childElements(gpxNs, QStringLiteral("trk"))) {
        for (const XmlNode* trkseg : trk->childElements(gpxNs, QStringLiteral("trkseg"))) {
            auto routeSegment = std::make_shared<RouteSegment>();
            std::optional<DateTime> previousTime;  // time of the last added track point (wptType)
            bool hasPrevious = false;
            for (const XmlNode* trkpt : trkseg->childElements(gpxNs, QStringLiteral("trkpt"))) {
                const WptType wpt = readWpt(*trkpt);
                // Skip track points with the same time as the previously added one.
                if (hasPrevious && wpt.time.value_or(DateTime::minValue()) == previousTime.value_or(DateTime::minValue())) continue;
                if (isTimerPaused(wpt)) {
                    if (!routeSegment->waypoints().empty()) routeSegments.push_back(routeSegment);
                    routeSegment = std::make_shared<RouteSegment>();
                } else {
                    std::optional<double> heartRate = heartRateAt(wpt.time);
                    if (const auto garminHeartRate = getGarminHeartRateFromWaypoint(wpt.extensions)) heartRate = garminHeartRate;
                    if (wpt.time) {
                        routeSegment->waypoints().push_back(
                            std::make_shared<Waypoint>(*wpt.time, LongLat(wpt.lon, wpt.lat), wpt.ele, heartRate, std::nullopt));
                        timedWaypointCount++;
                        previousTime = wpt.time;
                        hasPrevious = true;
                    }
                }
                waypointCount++;
            }
            if (!routeSegment->waypoints().empty()) routeSegments.push_back(routeSegment);
        }
    }
    if (timedWaypointCount == 0) {
        for (const XmlNode* rte : root->childElements(gpxNs, QStringLiteral("rte"))) {
            auto routeSegment = std::make_shared<RouteSegment>();
            for (const XmlNode* rtept : rte->childElements(gpxNs, QStringLiteral("rtept"))) {
                const WptType wpt = readWpt(*rtept);
                if (isTimerPaused(wpt)) {
                    if (!routeSegment->waypoints().empty()) routeSegments.push_back(routeSegment);
                    routeSegment = std::make_shared<RouteSegment>();
                } else {
                    const std::optional<double> heartRate = heartRateAt(wpt.time);
                    if (wpt.time) {
                        routeSegment->waypoints().push_back(
                            std::make_shared<Waypoint>(*wpt.time, LongLat(wpt.lon, wpt.lat), wpt.ele, heartRate, std::nullopt));
                        timedWaypointCount++;
                    }
                }
                waypointCount++;
            }
            if (!routeSegment->waypoints().empty()) routeSegments.push_back(routeSegment);
        }
    }

    routeSegments = Route::addMapReadingWaypoints(routeSegments, mapReadings);
    importResult_->setSucceeded(timedWaypointCount > 0);
    if (importResult_->succeeded()) {
        importResult_->setRoute(std::make_shared<Route>(routeSegments));
        auto lapCollection = std::make_shared<LapCollection>();
        const DateTime time = importResult_->route()->firstWaypoint()->time();
        if (gpxExtensions) {
            for (const auto& element : gpxExtensions->children) {
                if (!isElement(*element, QStringLiteral("st:activity"), sportTracksNs, QStringLiteral("activity"))) continue;
                // st:splits/st:split[@time]
                for (const XmlNode* splits : element->childElements(sportTracksNs, QStringLiteral("splits"))) {
                    for (const XmlNode* split : splits->childElements(sportTracksNs, QStringLiteral("split"))) {
                        if (!split->hasAttribute(QStringLiteral("time"))) continue;
                        const auto value = RouteImporterUtil::parseDouble(split->attribute(QStringLiteral("time")));
                        if (!value) throw Exception(QStringLiteral("Invalid split time: %1").arg(split->attribute(QStringLiteral("time"))));
                        lapCollection->add(std::make_shared<Lap>(time.addSeconds(*value), LapType::Lap));
                    }
                }
            }
        }
        if (lapCollection->count() == 0) {
            for (const XmlNode* wptNode : root->childElements(gpxNs, QStringLiteral("wpt"))) {
                const WptType wpt = readWpt(*wptNode);
                if (wpt.time) lapCollection->add(std::make_shared<Lap>(*wpt.time, LapType::Lap));
            }
        }
        for (const auto& segment : routeSegments) {
            lapCollection->add(std::make_shared<Lap>(segment->firstWaypoint()->time(), LapType::Start));
            lapCollection->add(std::make_shared<Lap>(segment->lastWaypoint()->time(), LapType::Stop));
        }
        importResult_->setLaps(lapCollection);
    } else if (waypointCount == 0) {
        importResult_->setError(ImportError::NoWaypoints);
    } else if (timedWaypointCount == 0) {
        importResult_->setError(ImportError::NoWaypointTimes);
    }

    // Polar heart rate file with the same name as the GPX file.
    if (!fileName_.isEmpty()) {
        const QFileInfo fileInfo(fileName_);
        const QString suffix = fileInfo.suffix();
        if (!suffix.isEmpty()) {
            const QString extension = QStringLiteral(".") + suffix;
            QString path = fileInfo.absoluteFilePath();
            path.replace(extension, QStringLiteral(".hrm"));  // like string.Replace: every occurrence
            // FastRoute: only when the import succeeded (the original threw a NullReferenceException otherwise).
            if (importResult_->succeeded() && QFileInfo::exists(path)) PolarHRMImporter().addLapsAndHRData(path, *importResult_);
        }
    }
    raiseEndWork();
}

std::optional<double> GPXImporter::getGarminHeartRateFromWaypoint(const XmlNode* extensions) {
    if (!extensions) return std::nullopt;
    for (const auto& element : extensions->children) {
        const QString& ns = element->namespaceUri;
        if ((ns != garminTrackPointExtensionsURI && ns != garminTrackPointExtensionsV2URI) || element->localName != QLatin1String("TrackPointExtension"))
            continue;
        for (const XmlNode* hr : element->descendants(ns, QStringLiteral("hr"))) {
            if (const auto result = RouteImporterUtil::parseLocalizedDouble(hr->innerText())) return result;
        }
    }
    return std::nullopt;
}

std::vector<DateTime> GPXImporter::filterMapReadings(const std::vector<DateTime>& mapReadings) {
    std::vector<DateTime> list;
    for (size_t i = 0; i + 1 < mapReadings.size(); i += 2) {
        if (!(mapReadings[i] < mapReadings[i + 1])) continue;
        if (list.empty() || mapReadings[i] > list.back()) {
            list.push_back(mapReadings[i]);
            list.push_back(mapReadings[i + 1]);
            continue;
        }
        for (size_t j = 0; j < list.size(); j += 2) {
            if (mapReadings[i] < list[j]) list[j] = mapReadings[i];
            if (j + 1 < list.size() && mapReadings[i] <= list[j + 1]) {
                // FastRoute: bounds check (the original could index past the end of the list).
                while (j + 1 < list.size() && mapReadings[i + 1] >= list[j + 1]) list.erase(list.begin() + static_cast<ptrdiff_t>(j + 1));
                if (list.size() % 2 == 1) list.insert(list.begin() + static_cast<ptrdiff_t>(j + 1), mapReadings[i + 1]);
                break;
            }
        }
    }
    return list;
}

}  // namespace fr::importers
