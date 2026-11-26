#include "core/importers/TCXImporter.h"

#include "core/Lap.h"
#include "core/LapCollection.h"
#include "core/Route.h"
#include "core/RouteSegment.h"
#include "core/Waypoint.h"
#include "core/importers/ImportResult.h"
#include "core/importers/RouteImporterUtil.h"
#include "core/importers/SessionSelector.h"
#include "core/importers/XmlNode.h"

#include <optional>

namespace fr::importers {

namespace {

const QString ns = QStringLiteral("http://www.garmin.com/xmlschemas/TrainingCenterDatabase/v2");

// XPathNavigator.ValueAsDouble (XmlConvert.ToDouble): throws on invalid numbers.
double valueAsDouble(const XmlNode* node) {
    const auto v = RouteImporterUtil::parseDouble(node->innerText());
    if (!v) throw Exception(QStringLiteral("The value '%1' of <%2> is not a valid number.").arg(node->innerText(), node->localName));
    return *v;
}

// DateTime.Parse(s).ToString("yyyy-MM-dd HH:mm:ss")
QString activityIdString(const QString& id) {
    const auto dt = RouteImporterUtil::parseDateTime(id);
    if (!dt) throw Exception(QStringLiteral("The string '%1' is not a valid DateTime.").arg(id));
    return RouteImporterUtil::formatSortableDateTime(*dt);
}

DateTime parseUtc(const QString& s) {
    const auto dt = RouteImporterUtil::parseDateTimeToUtc(s);
    if (!dt) throw Exception(QStringLiteral("The string '%1' is not a valid DateTime.").arg(s));
    return *dt;
}

}  // namespace

QDialog::DialogCode TCXImporter::showPreImportDialogs() {
    SessionSelector sessionSelector;
    raiseBeginWork();
    sessionSelector.setSessions(getAllActivities());
    raiseEndWork();
    const auto dialogResult = static_cast<QDialog::DialogCode>(sessionSelector.exec());
    if (dialogResult == QDialog::Accepted) setIdToImport(sessionSelector.selectedSession());
    return dialogResult;
}

void TCXImporter::import() {
    importResult_ = std::make_shared<ImportResult>();
    raiseBeginWork();
    const XmlNodePtr root = XmlNode::parseFile(fileName_);
    // "//ns:Activity"
    for (const XmlNode* activity : root->descendants(ns, QStringLiteral("Activity"))) {
        const XmlNode* idNode = activity->child(ns, QStringLiteral("Id"));
        if (!idNode) continue;
        // FastRoute: no id selected -> the first activity.
        if (!idToImport_.isEmpty() && activityIdString(idNode->innerText()) != idToImport_) continue;

        std::vector<RouteSegmentPtr> list;
        auto routeSegment = std::make_shared<RouteSegment>();
        const auto laps = activity->childElements(ns, QStringLiteral("Lap"));
        for (const XmlNode* lap : laps) {
            int trackIndex = 0;
            for (const XmlNode* track : lap->childElements(ns, QStringLiteral("Track"))) {
                if (trackIndex > 0) {
                    if (routeSegment->waypoints().size() > 1) list.push_back(routeSegment);
                    routeSegment = std::make_shared<RouteSegment>();
                }
                DateTime previousTime = DateTime::minValue();
                std::optional<LongLat> previousLongLat;  // C# LongLat was a reference type and could be null
                int trackpointIndex = 0;
                for (const XmlNode* trackpoint : track->childElements(ns, QStringLiteral("Trackpoint"))) {
                    auto waypoint = std::make_shared<Waypoint>();
                    const XmlNode* timeNode = trackpoint->child(ns, QStringLiteral("Time"));
                    if (!timeNode) throw Exception(QStringLiteral("A trackpoint without time was found."));
                    waypoint->setTime(parseUtc(timeNode->innerText()));
                    std::optional<LongLat> longLat;
                    if (const XmlNode* position = trackpoint->child(ns, QStringLiteral("Position"))) {
                        const XmlNode* lon = position->child(ns, QStringLiteral("LongitudeDegrees"));
                        const XmlNode* lat = position->child(ns, QStringLiteral("LatitudeDegrees"));
                        if (!lon || !lat) throw Exception(QStringLiteral("Incomplete trackpoint position."));
                        longLat = LongLat(valueAsDouble(lon), valueAsDouble(lat));
                        waypoint->setLongLat(*longLat);
                    }
                    if (const XmlNode* altitude = trackpoint->child(ns, QStringLiteral("AltitudeMeters"))) waypoint->setAltitude(valueAsDouble(altitude));
                    if (const XmlNode* heartRate = trackpoint->path(ns, {QStringLiteral("HeartRateBpm"), QStringLiteral("Value")}))
                        waypoint->setHeartRate(valueAsDouble(heartRate));
                    if (!waypoint->heartRate().has_value() && routeSegment->lastWaypoint())
                        waypoint->setHeartRate(routeSegment->lastWaypoint()->heartRate());
                    if (longLat && !(previousLongLat && *longLat == *previousLongLat) && waypoint->time() != previousTime) {
                        if (trackpointIndex == 1 && !previousLongLat && routeSegment->waypoints().empty()) waypoint->setTime(previousTime);
                        routeSegment->waypoints().push_back(waypoint);
                    }
                    previousLongLat = longLat;
                    previousTime = waypoint->time();
                    trackpointIndex++;
                }
                if (!previousLongLat && routeSegment->waypoints().size() > 1) routeSegment->waypoints().back()->setTime(previousTime);
                trackIndex++;
            }
        }
        if (routeSegment->waypoints().size() > 1) list.push_back(routeSegment);
        // The original then replaced waypoints whose LongLat was null with clones of their neighbours; since only
        // waypoints with a position are ever added to the segments, that code never had any effect.

        std::vector<double> elapsedTimes;
        auto lapCollection = std::make_shared<LapCollection>();
        if (!laps.empty()) {
            const DateTime startTime = parseUtc(laps.front()->attribute(QStringLiteral("StartTime")));
            double elapsed = 0.0;
            for (const XmlNode* lap : laps) {
                elapsedTimes.push_back(elapsed);
                const XmlNode* totalTime = lap->child(ns, QStringLiteral("TotalTimeSeconds"));
                if (!totalTime) throw Exception(QStringLiteral("A lap without TotalTimeSeconds was found."));
                elapsed += valueAsDouble(totalTime);
            }
            lapCollection = RouteImporterUtil::createLapsFromElapsedTimes(startTime, elapsedTimes, list);
        }
        importResult_->setRoute(std::make_shared<Route>(list));
        importResult_->setLaps(lapCollection);
        importResult_->setSucceeded(!importResult_->route()->segments().empty());
        if (importResult_->route()->segments().empty()) importResult_->setError(ImportError::NoWaypoints);
        break;
    }
    raiseEndWork();
}

QStringList TCXImporter::getAllActivities() const {
    QStringList list;
    const XmlNodePtr root = XmlNode::parseFile(fileName_);
    // "/ns:TrainingCenterDatabase/ns:Activities/ns:Activity"
    if (root->localName != QLatin1String("TrainingCenterDatabase") || root->namespaceUri != ns) return list;
    for (const XmlNode* activities : root->childElements(ns, QStringLiteral("Activities"))) {
        for (const XmlNode* activity : activities->childElements(ns, QStringLiteral("Activity"))) {
            const XmlNode* id = activity->child(ns, QStringLiteral("Id"));
            if (!id) continue;  // FastRoute: the original threw a NullReferenceException
            list.append(activityIdString(id->innerText()));
        }
    }
    return list;
}

}  // namespace fr::importers
