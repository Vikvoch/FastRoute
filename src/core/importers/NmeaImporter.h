// FastRoute addition (not in the original QuickRoute): imports NMEA 0183 logs (.nmea, .nma, .log).
//
// Uses $--RMC (date, UTC time, position; status 'V' fixes are skipped) and $--GGA (UTC time, position,
// altitude; fix quality 0 is skipped) from any talker (GP, GN, GL, GA, BD, ...). Sentences with a wrong
// "*hh" checksum are ignored (sentences without checksum are accepted). Text before the '$' on a line
// (e.g. logger timestamps) is ignored. RMC and GGA sentences with the same time are merged into one
// waypoint; GGA sentences get their date from the RMC sentences (with midnight rollover). At least one RMC
// sentence is required (GGA alone has no date). The whole log is one route segment.
#pragma once

#include "core/importers/ActivityFileImporter.h"

namespace fr::importers {

class NmeaImporter : public ActivityFileImporter {
public:
    ParsedActivity parseData(const QByteArray& data) const override { return parse(data); }
    static ParsedActivity parse(const QByteArray& data);
    // Validates the optional "*hh" checksum of a sentence starting with '$' (true if absent or correct).
    static bool isChecksumValid(const QString& sentence);
};

}  // namespace fr::importers
