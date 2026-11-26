// Port of QuickRoute.BusinessEntities.Importers.TCX.TCXImporter (Garmin Training Center .tcx files).
#pragma once

#include "core/importers/IRouteFileImporter.h"
#include "core/importers/ImportersFwd.h"

#include <QStringList>

namespace fr::importers {

class TCXImporter : public IRouteFileImporter {
public:
    const ImportResultPtr& importResult() const override { return importResult_; }
    void setImportResult(const ImportResultPtr& v) override { importResult_ = v; }
    const QString& fileName() const override { return fileName_; }
    void setFileName(const QString& v) override { fileName_ = v; }

    // Activity id formatted as "yyyy-MM-dd HH:mm:ss" (local time), as listed by the session selector.
    const QString& idToImport() const { return idToImport_; }
    void setIdToImport(const QString& v) { idToImport_ = v; }

    // Shows the SessionSelector with all activities of the file.
    QDialog::DialogCode showPreImportDialogs() override;
    // FastRoute: if idToImport() is empty (showPreImportDialogs() not called) the first activity is imported.
    void import() override;

    // FastRoute: public for non-interactive use (the original's GetAllActivities was private).
    QStringList getAllActivities() const;

private:
    QString idToImport_;
    QString fileName_;
    ImportResultPtr importResult_;
};

}  // namespace fr::importers
