// FastRoute addition (not in the original QuickRoute): imports Suunto activity logs - .sml (Suunto
// Ambit / Moveslink2 "sml" files) and Movescount / Moveslink2 .xml logs. Both store <Sample> elements:
//   <UTC> (ISO time) and/or <Time> (seconds since start), <Latitude>/<Longitude> in radians,
//   <Altitude> (barometric, metres), <GPSAltitude>, <HR> in Hz (bpm = Hz * 60),
//   <Events><Lap>...</Lap></Events> (lap markers), <Events><Pause><State>True|False</State></Pause></Events>.
// Times: <UTC> if present, otherwise the start time derived from the first sample with both UTC and Time,
// or the header <DateTime> (local time) + <Time>.
// Samples with a position become waypoints; heart rate and barometric altitude are taken from the latest
// sample at or before the waypoint (Suunto writes them in separate periodic samples); GPS altitude is the
// fallback for the altitude. If no sample contains heart rate but an <R-R><Data> block (R-R intervals in ms,
// starting at the log start) exists, the heart rate is computed from the R-R intervals (5 s window).
// A pause (Pause State=True) ends the current route segment. Lap events become laps.
#pragma once

#include "core/importers/ActivityFileImporter.h"

namespace fr::importers {

class SuuntoSmlImporter : public ActivityFileImporter {
public:
    ParsedActivity parseData(const QByteArray& data) const override { return parse(data); }
    static ParsedActivity parse(const QByteArray& data);
};

}  // namespace fr::importers
