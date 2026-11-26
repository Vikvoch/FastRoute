// Port of QuickRoute.BusinessEntities.Importers.QuickRoute.QuickRouteImporter.
// Imports the route and laps of the first session of a QuickRoute document (.qrt, .xml or QuickRoute .jpg).
#pragma once

#include "core/importers/IRouteFileImporter.h"
#include "core/importers/ImportersFwd.h"

namespace fr::importers {

class QuickRouteImporter : public IRouteFileImporter {
public:
    const ImportResultPtr& importResult() const override { return importResult_; }
    void setImportResult(const ImportResultPtr& v) override { importResult_ = v; }
    const QString& fileName() const override { return fileName_; }
    void setFileName(const QString& v) override { fileName_ = v; }

    QDialog::DialogCode showPreImportDialogs() override { return QDialog::Accepted; }
    void import() override;

private:
    QString fileName_;
    ImportResultPtr importResult_;
};

}  // namespace fr::importers
