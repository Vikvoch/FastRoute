// Port of QuickRoute.BusinessEntities.Importers.Navilock.NavilockImporter (Navilock .act XML files).
#pragma once

#include "core/importers/IRouteFileImporter.h"
#include "core/importers/ImportersFwd.h"

namespace fr::importers {

class NavilockImporter : public IRouteFileImporter {
public:
    const ImportResultPtr& importResult() const override { return importResult_; }
    void setImportResult(const ImportResultPtr& v) override { importResult_ = v; }
    const QString& fileName() const override { return fileName_; }
    void setFileName(const QString& v) override { fileName_ = v; }

    QDialog::DialogCode showPreImportDialogs() override { return QDialog::Accepted; }
    // Note: like the original, waypoint times are local times (DateTimeKind::Unspecified); laps are UTC.
    void import() override;

private:
    QString fileName_;
    ImportResultPtr importResult_;
};

}  // namespace fr::importers
