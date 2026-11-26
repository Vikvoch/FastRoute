// Port of QuickRoute.BusinessEntities.Importers.GPX.GPXImporter.
//
// The original deserialised the file with XmlSerializer-generated gpx11Type classes (GPX 1.0 files were
// converted by replacing the namespace). This port reads the same elements with a small element tree
// (XmlNode / QXmlStreamReader). Supported:
//   * GPX 1.0 and 1.1 tracks (trk/trkseg/trkpt) and, if no timed track points exist, routes (rte/rtept)
//   * <extensions><timerPaused/></extensions> track points split segments
//   * Garmin TrackPointExtension heart rate (v1, and FastRoute: also v2)
//   * SportTracks "st:activity" heart rate track and splits, QuickRoute "mr:map-reading" extensions
//   * waypoints (wpt) with times become laps when there are no splits
//   * Polar ProTrainer time correction and a .hrm file next to the .gpx file
#pragma once

#include "core/Foundation.h"
#include "core/importers/IRouteFileImporter.h"
#include "core/importers/ImportersFwd.h"

#include <QByteArray>

#include <optional>
#include <vector>

namespace fr::importers {

class XmlNode;

class GPXImporter : public IRouteFileImporter {
public:
    const ImportResultPtr& importResult() const override { return importResult_; }
    void setImportResult(const ImportResultPtr& v) override { importResult_ = v; }
    const QString& fileName() const override { return fileName_; }
    void setFileName(const QString& v) override { fileName_ = v; }

    QDialog::DialogCode showPreImportDialogs() override { return QDialog::Accepted; }
    void import() override;

    // FastRoute: imports GPX data held in memory (fileName() is only used to look for a .hrm file).
    void importFromData(const QByteArray& data);

private:
    static std::optional<double> getGarminHeartRateFromWaypoint(const XmlNode* extensions);
    static std::vector<DateTime> filterMapReadings(const std::vector<DateTime>& mapReadings);

    QString fileName_;
    ImportResultPtr importResult_;
};

}  // namespace fr::importers
