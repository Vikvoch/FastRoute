// Port of QuickRoute.BusinessEntities.Importers.Polar.PolarHRMImporter.
// Adds laps and heart rate / altitude data from a Polar .hrm file to an already imported route.
#pragma once

#include "core/importers/ImportersFwd.h"

#include <QString>

namespace fr::importers {

class PolarHRMImporter {
public:
    void addLapsAndHRData(const QString& fileName, ImportResult& importResult);

private:
    enum class HRMSection { None, Params, Note, IntTimes, IntNotes, ExtraData, Summary_123, Summary_TH, HRZones, SwapTimes, Trip, HRData };
    static double timeStringToSeconds(const QString& value);
    static HRMSection stringToHRMSection(const QString& s);
};

}  // namespace fr::importers
