#include "core/importers/NavilockImporter.h"

#include "core/Lap.h"
#include "core/LapCollection.h"
#include "core/Route.h"
#include "core/RouteSegment.h"
#include "core/Waypoint.h"
#include "core/importers/ImportResult.h"
#include "core/importers/RouteImporterUtil.h"
#include "core/importers/XmlNode.h"

namespace fr::importers {

namespace {

QString value(const XmlNode* parent, const QString& name) {
    const XmlNode* node = parent->child(QString(), name);
    return node ? node->innerText() : QString();
}

// Convert.ToDouble(LocalizeDecimalString(s)): throws on invalid numbers.
double toDouble(const XmlNode* node) {
    const auto v = RouteImporterUtil::parseLocalizedDouble(node->innerText());
    if (!v) throw Exception(QStringLiteral("Input string '%1' was not in a correct format.").arg(node->innerText()));
    return *v;
}

}  // namespace

void NavilockImporter::import() {
    importResult_ = std::make_shared<ImportResult>();
    raiseBeginWork();
    auto lapCollection = std::make_shared<LapCollection>();
    auto routeSegment = std::make_shared<RouteSegment>();
    const XmlNodePtr root = XmlNode::parseFile(fileName_);
    std::vector<XmlNode*> trackMasters;
    std::vector<XmlNode*> trackPoints;
    if (root->localName == QLatin1String("NewDataSet") && root->namespaceUri.isEmpty()) {
        trackMasters = root->childElements(QString(), QStringLiteral("trackmaster"));
        trackPoints = root->childElements(QString(), QStringLiteral("TrackPoints"));
    }
    DateTime startTime = DateTime::minValue();
    DateTime endTime = DateTime::minValue();
    int count = 0;
    const int total = static_cast<int>(trackMasters.size() + trackPoints.size());
    for (const XmlNode* trackMaster : trackMasters) {
        if (startTime == DateTime::minValue()) {
            const DateTime date = RouteImporterUtil::parseDateTime(value(trackMaster, QStringLiteral("TrackName"))).value_or(DateTime::minValue());
            const TimeSpan start = RouteImporterUtil::parseTimeSpan(value(trackMaster, QStringLiteral("StartTime"))).value_or(TimeSpan());
            const TimeSpan duration = RouteImporterUtil::parseTimeSpan(value(trackMaster, QStringLiteral("Duration"))).value_or(TimeSpan());
            startTime = date.add(start);
            endTime = startTime.add(duration);
        }
        const TimeSpan accruedTime = RouteImporterUtil::parseTimeSpan(value(trackMaster, QStringLiteral("AccruedTime"))).value_or(TimeSpan());
        const DateTime lapTime = startTime.add(accruedTime);
        if (lapTime != endTime) lapCollection->add(std::make_shared<Lap>(lapTime, LapType::Lap));
        count++;
        if (!workProgress.empty() && count % 10 == 0) raiseWorkProgress(static_cast<double>(count) / static_cast<double>(total));
    }
    lapCollection->add(std::make_shared<Lap>(startTime, LapType::Start));
    lapCollection->add(std::make_shared<Lap>(endTime, LapType::Stop));
    DateTime time = startTime;
    for (const XmlNode* trackPoint : trackPoints) {
        const XmlNode* latitude = trackPoint->child(QString(), QStringLiteral("Latitude"));
        const XmlNode* longitude = trackPoint->child(QString(), QStringLiteral("Longitude"));
        const XmlNode* altitude = trackPoint->child(QString(), QStringLiteral("Altitude"));
        const XmlNode* heartRate = trackPoint->child(QString(), QStringLiteral("HeartRate"));
        const XmlNode* intervalTime = trackPoint->child(QString(), QStringLiteral("IntervalTime"));
        if (latitude && longitude && intervalTime) {
            auto waypoint = std::make_shared<Waypoint>();
            waypoint->setLongLat(LongLat(toDouble(longitude), toDouble(latitude)));
            if (altitude) waypoint->setAltitude(toDouble(altitude));
            if (heartRate) waypoint->setHeartRate(toDouble(heartRate));
            time = time.addSeconds(toDouble(intervalTime));
            waypoint->setTime(time);
            routeSegment->waypoints().push_back(waypoint);
        }
        count++;
        if (!workProgress.empty() && count % 10 == 0) raiseWorkProgress(static_cast<double>(count) / static_cast<double>(total));
    }
    importResult_->setLaps(lapCollection);
    importResult_->setRoute(std::make_shared<Route>(std::vector<RouteSegmentPtr>{routeSegment}));
    importResult_->setSucceeded(true);
    raiseEndWork();
}

}  // namespace fr::importers
