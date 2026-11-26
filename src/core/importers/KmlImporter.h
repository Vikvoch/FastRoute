// FastRoute addition (not in the original QuickRoute): imports tracks from Google Earth KML / KMZ files.
//
// Supported track representations, in order of preference (the first one that yields timed positions wins,
// since many writers store the same track both as a gx:Track and as a LineString):
//   1. <gx:Track> (also inside <gx:MultiTrack>, and KML 2.3 <Track>): <when> + <gx:coord> "lon lat alt";
//      heart rate from ExtendedData/SchemaData/gx:SimpleArrayData named "heartrate"/"hr"/...;
//      one route segment per track.
//   2. Point placemarks with <TimeStamp><when> (or <TimeSpan><begin>): one segment per folder, sorted by time.
//   3. <LineString> in a placemark with <TimeSpan> begin and end: times are distributed along the line
//      proportionally to distance (constant speed).
// Files without any times are rejected (ImportError::NoWaypointTimes with an explanatory error message).
// KMZ: the zip archive's doc.kml (or the first .kml entry) is read. Requires miniz (FR_HAVE_MINIZ).
#pragma once

#include "core/importers/ActivityFileImporter.h"

namespace fr::importers {

class KmlImporter : public ActivityFileImporter {
public:
    ParsedActivity parseData(const QByteArray& data) const override { return parse(data); }

    // KML or KMZ data (KMZ detected by the zip signature).
    static ParsedActivity parse(const QByteArray& data);
    static ParsedActivity parseKml(const QByteArray& kmlData);
    // Throws fr::Exception if the data is not a zip archive containing a .kml file.
    static QByteArray extractKmlFromKmz(const QByteArray& kmzData);
    static bool isZip(const QByteArray& data);
};

}  // namespace fr::importers
