// Port of QuickRoute.BusinessEntities.Importers.FIT.FITImporter (Garmin FIT activity files).
//
// FastRoute robustness additions (the original only understood simple early FIT files):
//   * developer data fields in definition messages (header bit 5) are skipped correctly
//   * compressed timestamp headers are never treated as definition messages; messages without a timestamp
//     field and a normal header keep the previous timestamp (the original advanced it by up to 32 s)
//   * field sizes are checked before reading values; truncated data ends decoding instead of crashing
//   * record (20) altitude falls back to enhanced_altitude (field 78) when altitude (field 2) is absent
//   * session (18) and event (21) messages - and all other messages - are skipped
//   * a file without any positions results in ImportError::NoWaypoints instead of an empty route
#pragma once

#include "core/Foundation.h"
#include "core/importers/IRouteFileImporter.h"
#include "core/importers/ImportersFwd.h"

#include <QByteArray>

#include <optional>
#include <vector>

namespace fr::importers {

class FITImporter : public IRouteFileImporter {
public:
    const ImportResultPtr& importResult() const override { return importResult_; }
    void setImportResult(const ImportResultPtr& v) override { importResult_ = v; }
    const QString& fileName() const override { return fileName_; }
    void setFileName(const QString& v) override { fileName_ = v; }

    QDialog::DialogCode showPreImportDialogs() override { return QDialog::Accepted; }
    // Errors are caught and stored in importResult()->exception() (like the original).
    void import() override;
    // FastRoute: imports FIT data held in memory.
    void importFromData(const QByteArray& data);

    struct FITWaypoint {
        DateTime time;
        double latitude = 0.0;
        double longitude = 0.0;
        std::optional<int> heartRate;
        std::optional<double> altitude;
    };
    struct FITLap {
        DateTime time;
    };
    struct FITData {
        std::vector<FITWaypoint> waypoints;
        std::vector<FITLap> laps;
    };
    // Decodes the header and data records. Throws fr::Exception on invalid files.
    static FITData decode(const QByteArray& data);

private:
    QString fileName_;
    ImportResultPtr importResult_;
};

}  // namespace fr::importers
