// FastRoute: intermediate result of the additional activity file parsers (KML/KMZ, IGC, NMEA, Suunto SML,
// TrainingPeaks PWX). Not part of the original QuickRoute; the parsers are pure functions that fill this
// structure and the importer classes turn it into an ImportResult the same way GPXImporter does.
#pragma once

#include "core/Foundation.h"
#include "core/Fwd.h"
#include "core/RouteSegment.h"
#include "core/Waypoint.h"

#include <QString>

#include <vector>

namespace fr::importers {

struct ParsedActivity {
    // One segment per continuous track; empty segments are dropped by the importers.
    std::vector<RouteSegmentPtr> segments;
    // Intermediate lap times (LapType::Lap), UTC. Start/Stop laps are added per segment by the importer.
    std::vector<DateTime> lapTimes;
    // Number of track points seen in the file (GPXImporter's "num") and number of points that had a time
    // and were added to a segment ("num2"). Used to choose ImportError::NoWaypoints / NoWaypointTimes.
    int waypointCount = 0;
    int timedWaypointCount = 0;
    // Non-empty when the file could not be parsed or lacks essential information (e.g. no times).
    QString errorMessage;

    // Appends a waypoint to the segment like GPXImporter: a point with the same time as the previously added
    // point of the segment is skipped. FastRoute: points going back in time are skipped too (the Route time
    // lookups require increasing times). Returns true if the waypoint was added.
    static bool appendWaypoint(RouteSegment& segment, const WaypointPtr& waypoint) {
        if (!segment.waypoints().empty() && waypoint->time() <= segment.waypoints().back()->time()) return false;
        segment.waypoints().push_back(waypoint);
        return true;
    }

    // Number of waypoints in all segments.
    int totalWaypoints() const {
        int n = 0;
        for (const auto& s : segments) n += static_cast<int>(s->waypoints().size());
        return n;
    }
};

}  // namespace fr::importers
