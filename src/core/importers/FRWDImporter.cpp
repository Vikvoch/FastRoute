#include "core/importers/FRWDImporter.h"

#include "core/Lap.h"
#include "core/LapCollection.h"
#include "core/Route.h"
#include "core/RouteSegment.h"
#include "core/Waypoint.h"
#include "core/importers/ImportResult.h"
#include "core/importers/RouteImporterUtil.h"

#include <cmath>

namespace fr::importers {

void FRWDImporter::import() {
    importResult_ = std::make_shared<ImportResult>();
    raiseBeginWork();
    const QStringList lines = RouteImporterUtil::readAllLines(fileName_);
    qsizetype lineIndex = 0;
    auto endOfStream = [&] { return lineIndex >= lines.size(); };
    auto readLine = [&]() -> QString { return endOfStream() ? QString() : lines[lineIndex++]; };  // null at EOF

    auto routeSegment = std::make_shared<RouteSegment>();
    auto lapCollection = std::make_shared<LapCollection>();
    for (int i = 0; i < 3; i++) readLine();
    QStringList array = readLine().split('\t');
    DateTime startTime = DateTime::minValue();
    if (array.size() > 1) {
        // The time is taken from two characters before the first ':' to two characters after the last ':'
        // (DateTime.TryParse of a time only string gives today's date).
        const QString& s = array[1];
        const qsizetype first = s.indexOf(':');
        const qsizetype last = s.lastIndexOf(':');
        const qsizetype length = last + 2 - first + 2 + 1;
        if (length > 0 && first >= 2) {  // FastRoute: first >= 2 avoids the original's ArgumentOutOfRangeException
            if (const auto result = RouteImporterUtil::parseDateTime(s.mid(first - 2, length))) startTime = result->toUniversalTime();
        }
    }
    // Skip the header blocks (five empty lines).
    int emptyLines = 0;
    while (emptyLines < 5 && !endOfStream()) {
        if (readLine().isEmpty()) emptyLines++;
    }
    readLine();
    readLine();
    while (!endOfStream()) {
        const QString text = readLine();
        if (text.isEmpty()) break;
        array = text.split('\t');
        if (array.size() < 10) throw Exception(QStringLiteral("Invalid FRWD data line: %1").arg(text));
        bool ok = false;
        const int seconds = array[0].trimmed().toInt(&ok);
        if (!ok) throw Exception(QStringLiteral("Invalid FRWD time value: %1").arg(array[0]));
        auto waypoint = std::make_shared<Waypoint>();
        waypoint->setTime(startTime.addSeconds(seconds));
        waypoint->setLongLat(LongLat(parseFRWDLongLatString(array[5]), parseFRWDLongLatString(array[4])));
        waypoint->setAltitude(RouteImporterUtil::parseLocalizedDouble(array[6]).value_or(0.0));
        waypoint->setHeartRate(RouteImporterUtil::parseLocalizedDouble(array[9]).value_or(0.0));
        routeSegment->waypoints().push_back(waypoint);
        if (!array[1].isEmpty()) lapCollection->add(std::make_shared<Lap>(waypoint->time(), LapType::Lap));
    }
    if (lapCollection->count() > 0) (*lapCollection)[0]->setLapType(LapType::Start);
    if (lapCollection->count() > 1) (*lapCollection)[lapCollection->count() - 1]->setLapType(LapType::Stop);
    importResult_->setLaps(lapCollection);
    if (!routeSegment->waypoints().empty()) {
        importResult_->setRoute(std::make_shared<Route>(std::vector<RouteSegmentPtr>{routeSegment}));
        importResult_->setSucceeded(true);
    } else {
        importResult_->setSucceeded(false);
        importResult_->setError(ImportError::NoWaypoints);
    }
    raiseEndWork();
}

double FRWDImporter::parseFRWDLongLatString(const QString& s) {
    double result = RouteImporterUtil::parseLocalizedDouble(s).value_or(0.0);
    const bool negative = result < 0.0;
    result = std::abs(result);
    return (negative ? -1.0 : 1.0) * (std::floor(result / 100.0) + std::fmod(result, 100.0) / 60.0);
}

}  // namespace fr::importers
