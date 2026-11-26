// FastRoute addition (not in the original QuickRoute): imports TrainingPeaks / Peaksware .pwx files.
//
//   <pwx><workout><time>start (xsd:dateTime; without zone = local time)</time>
//     <segment><summarydata><beginning>s</beginning><duration>s</duration></summarydata></segment>...
//     <sample><timeoffset>s</timeoffset><hr/><lat/><lon/><alt/>...</sample>...
//   </workout></pwx>
// Each workout is one route segment; samples with lat/lon become waypoints (heart rate is carried over from
// the previous sample when missing, like TCXImporter). Segment boundaries (beginning and beginning +
// duration) inside the route become laps.
#pragma once

#include "core/importers/ActivityFileImporter.h"

namespace fr::importers {

class PwxImporter : public ActivityFileImporter {
public:
    ParsedActivity parseData(const QByteArray& data) const override { return parse(data); }
    static ParsedActivity parse(const QByteArray& data);
};

}  // namespace fr::importers
