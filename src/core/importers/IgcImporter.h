// FastRoute addition (not in the original QuickRoute): imports IGC flight recorder files (.igc).
//
// B records "BHHMMSSDDMMmmmNDDDMMmmmEVPPPPPGGGGG" give UTC time, position (degrees + thousandths of minutes),
// validity (A = 3D fix, V = 2D / no GPS altitude), pressure and GNSS altitude. The date comes from the
// HFDTE header ("HFDTE010203" or "HFDTEDATE:010203,01" = 1 Feb 2003). Time going back by more than 12 hours
// is treated as a UTC midnight rollover. Altitude: GNSS altitude for 'A' fixes, otherwise the pressure
// altitude (if non-zero). Records at 0°/0° are skipped. The whole file is one route segment.
#pragma once

#include "core/importers/ActivityFileImporter.h"

namespace fr::importers {

class IgcImporter : public ActivityFileImporter {
public:
    ParsedActivity parseData(const QByteArray& data) const override { return parse(data); }
    static ParsedActivity parse(const QByteArray& data);
};

}  // namespace fr::importers
