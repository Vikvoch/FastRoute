// Port of QuickRoute.BusinessEntities.Importers.GPSDevice.
#pragma once

#include "core/importers/IGPSDeviceImporter.h"
#include "core/importers/ImportersFwd.h"

#include <QString>

namespace fr::importers {

class GPSDevice {
public:
    explicit GPSDevice(const IGPSDeviceImporterPtr& importer) : importer_(importer) {}

    const IGPSDeviceImporterPtr& importer() const { return importer_; }
    void setImporter(const IGPSDeviceImporterPtr& v) { importer_ = v; }

    // Device name, with " (not connected)" when only cached data exists.
    QString toString() const;

private:
    IGPSDeviceImporterPtr importer_;
};

}  // namespace fr::importers
