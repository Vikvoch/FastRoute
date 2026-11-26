#include "core/importers/PolarHRMImporter.h"

#include "core/Lap.h"
#include "core/LapCollection.h"
#include "core/Route.h"
#include "core/RouteSegment.h"
#include "core/Waypoint.h"
#include "core/importers/ImportResult.h"
#include "core/importers/RouteImporterUtil.h"

#include <vector>

namespace fr::importers {

void PolarHRMImporter::addLapsAndHRData(const QString& fileName, ImportResult& importResult) {
    // FastRoute: guard against a failed import (the original would throw a NullReferenceException).
    if (!importResult.route() || !importResult.route()->firstWaypoint()) return;
    const QStringList lines = RouteImporterUtil::readAllLines(fileName);
    HRMSection section = HRMSection::None;
    const DateTime time = importResult.route()->firstWaypoint()->time();
    std::vector<double> heartRates;
    std::vector<double> altitudes;
    int intTimesLineCount = 0;
    for (const QString& text : lines) {
        if (text.startsWith('[')) {
            section = stringToHRMSection(text);
            continue;
        }
        switch (section) {
            case HRMSection::IntTimes: {
                if (text.isEmpty()) break;
                const QStringList array = text.split('\t');
                // Each interval has 5 lines; the first one starts with the lap time.
                if (intTimesLineCount % 5 == 0 && array.size() == 5) {
                    const double seconds = timeStringToSeconds(array[0]);
                    const DateTime dateTime = time.addSeconds(seconds);
                    const auto& laps = importResult.laps();
                    if (seconds != 0.0 && laps && !laps->empty() && dateTime > (*laps)[0]->time() && dateTime < (*laps)[laps->count() - 1]->time())
                        laps->add(std::make_shared<Lap>(dateTime, LapType::Lap));
                }
                intTimesLineCount++;
                break;
            }
            case HRMSection::HRData: {
                const QStringList array = text.split('\t');
                if (array.size() == 3) {
                    const auto hr = RouteImporterUtil::parseLocalizedDouble(array[0]);
                    const auto alt = RouteImporterUtil::parseLocalizedDouble(array[2]);
                    if (hr && alt) {  // FastRoute: Convert.ToDouble would throw on invalid numbers
                        heartRates.push_back(*hr);
                        altitudes.push_back(*alt);
                    }
                }
                break;
            }
            default:
                break;
        }
    }
    size_t index = 0;
    for (const auto& segment : importResult.route()->segments()) {
        for (const auto& waypoint : segment->waypoints()) {
            if (index < heartRates.size()) {
                waypoint->setHeartRate(heartRates[index]);
                waypoint->setAltitude(altitudes[index]);
                index++;
            }
        }
    }
}

double PolarHRMImporter::timeStringToSeconds(const QString& value) {
    const QStringList array = value.split(':');
    if (array.size() == 3) {
        const QStringList array2 = array[2].split('.');
        const double tenths = array2.size() > 1 ? RouteImporterUtil::parseDouble(array2[1]).value_or(0.0) : 0.0;
        return static_cast<double>(3600 * array[0].trimmed().toInt() + 60 * array[1].trimmed().toInt() + array2[0].trimmed().toInt()) + tenths / 10.0;
    }
    return 0.0;
}

PolarHRMImporter::HRMSection PolarHRMImporter::stringToHRMSection(const QString& s) {
    if (s == QLatin1String("[Params]")) return HRMSection::Params;
    if (s == QLatin1String("[Note]")) return HRMSection::Note;
    if (s == QLatin1String("[IntTimes]")) return HRMSection::IntTimes;
    if (s == QLatin1String("[IntNotes]")) return HRMSection::IntNotes;
    if (s == QLatin1String("[ExtraData]")) return HRMSection::ExtraData;
    if (s == QLatin1String("[Summary-123]")) return HRMSection::Summary_123;
    if (s == QLatin1String("[Summary-TH]")) return HRMSection::Summary_TH;
    if (s == QLatin1String("[HRZones]")) return HRMSection::HRZones;
    if (s == QLatin1String("[SwapTimes]")) return HRMSection::SwapTimes;
    if (s == QLatin1String("[Trip]")) return HRMSection::Trip;
    if (s == QLatin1String("[HRData]")) return HRMSection::HRData;
    return HRMSection::None;
}

}  // namespace fr::importers
