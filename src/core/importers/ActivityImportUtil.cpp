#include "core/importers/ActivityImportUtil.h"

#include "core/Lap.h"
#include "core/LapCollection.h"
#include "core/LapType.h"
#include "core/Route.h"
#include "core/importers/ImportResult.h"

#include <QLocale>

namespace fr::importers {

std::optional<DateTime> ActivityImportUtil::parseXmlDateTime(const QString& s) {
    const auto parsed = DateTime::parseIso(s.trimmed());
    if (!parsed) return std::nullopt;
    // Utc stays as is; Unspecified is treated as local time (DateTime.Parse(...).ToUniversalTime()).
    return parsed->toUniversalTime();
}

std::optional<double> ActivityImportUtil::parseDouble(const QString& s) {
    bool ok = false;
    const double v = QLocale::c().toDouble(s.trimmed(), &ok);
    if (!ok || !std::isfinite(v)) return std::nullopt;
    return v;
}

void ActivityImportUtil::fillImportResult(ParsedActivity& activity, ImportResult& result) {
    std::vector<RouteSegmentPtr> segments;
    for (const auto& s : activity.segments)
        if (!s->waypoints().empty()) segments.push_back(s);

    result.setSucceeded(activity.timedWaypointCount > 0 && !segments.empty() && activity.errorMessage.isEmpty());
    if (result.succeeded()) {
        result.setRoute(std::make_shared<Route>(segments));
        auto laps = std::make_shared<LapCollection>();
        // FastRoute: intermediate laps outside the route's time span are ignored.
        const DateTime first = segments.front()->firstWaypoint()->time();
        const DateTime last = segments.back()->lastWaypoint()->time();
        for (const auto& t : activity.lapTimes) {
            const DateTime utc = t.toUniversalTime();
            if (utc > first && utc < last && !laps->exists(utc)) laps->add(std::make_shared<Lap>(utc, LapType::Lap));
        }
        for (const auto& s : segments) {
            laps->add(std::make_shared<Lap>(s->firstWaypoint()->time(), LapType::Start));
            laps->add(std::make_shared<Lap>(s->lastWaypoint()->time(), LapType::Stop));
        }
        result.setLaps(laps);
        result.setError(ImportError::Succeeded);
    } else {
        if (activity.waypointCount == 0)
            result.setError(ImportError::NoWaypoints);
        else if (activity.timedWaypointCount == 0)
            result.setError(ImportError::NoWaypointTimes);
        else
            result.setError(ImportError::Unknown);
        if (!activity.errorMessage.isEmpty()) result.setErrorMessage(activity.errorMessage);
    }
}

}  // namespace fr::importers
