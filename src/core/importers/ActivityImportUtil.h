// FastRoute: helpers shared by the additional activity importers (KML/KMZ, IGC, NMEA, Suunto SML, PWX).
// Not part of the original QuickRoute.
#pragma once

#include "core/Foundation.h"
#include "core/Fwd.h"
#include "core/importers/ParsedActivity.h"

#include <QString>

#include <optional>

namespace fr::importers {

class ImportResult;

class ActivityImportUtil {
public:
    // Parses an xsd:dateTime. Times with a zone designator are converted to UTC; times without one are
    // interpreted as local time and converted to UTC (like .NET DateTime.Parse(...).ToUniversalTime(), which
    // the GPX and TCX importers use).
    static std::optional<DateTime> parseXmlDateTime(const QString& s);

    // Parses a double with '.' as decimal separator (invariant culture).
    static std::optional<double> parseDouble(const QString& s);

    // Converts the parsed activity into the import result exactly like GPXImporter.ImportGPX11 does:
    // Succeeded when at least one timed waypoint exists; Route from the non-empty segments; Lap laps for
    // activity.lapTimes; Start/Stop laps at the first/last waypoint of each segment; otherwise
    // ImportError::NoWaypoints / NoWaypointTimes and activity.errorMessage as error message.
    static void fillImportResult(ParsedActivity& activity, ImportResult& result);
};

}  // namespace fr::importers
