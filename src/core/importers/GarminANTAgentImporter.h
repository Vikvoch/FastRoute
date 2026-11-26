// Port of QuickRoute.BusinessEntities.Importers.Garmin.ANTAgent.GarminANTAgentImporter.
// path() is the Garmin ANT Agent devices folder (default "%APPDATA%\GARMIN\Devices\", set by
// SupportedImportFormatManager); each sub folder is an ANTDevice.
#pragma once

#include "core/importers/IGPSDeviceImporter.h"
#include "core/importers/ImportersFwd.h"

#include <vector>

namespace fr::importers {

class GarminANTAgentImporter : public IGPSDeviceImporter {
public:
    const ImportResultPtr& importResult() const override { return importResult_; }
    void setImportResult(const ImportResultPtr& v) override { importResult_ = v; }

    const QString& path() const { return path_; }
    void setPath(const QString& v) { path_ = v; }

    bool isConnected() const override;
    bool cachedDataExists() const override { return isConnected(); }
    QString deviceName() const override { return QStringLiteral("Garmin ANT Agent"); }

    QDialog::DialogCode showPreImportDialogs() override;
    void import() override;
    void refresh() override {}

    // FastRoute: non-interactive access. History items of all devices, newest device folder entries first
    // (the original inserted each item at index 0).
    std::vector<HistoryItemPtr> getHistoryItems() const;
    const HistoryItemPtr& itemToImport() const { return itemToImport_; }
    void setItemToImport(const HistoryItemPtr& v) { itemToImport_ = v; }

private:
    QString path_;
    HistoryItemPtr itemToImport_;
    ImportResultPtr importResult_;
};

}  // namespace fr::importers
