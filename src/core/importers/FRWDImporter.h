// Port of QuickRoute.BusinessEntities.Importers.FRWD.FRWDImporter (FRWD tab separated text files).
#pragma once

#include "core/importers/IRouteFileImporter.h"
#include "core/importers/ImportersFwd.h"

namespace fr::importers {

class FRWDImporter : public IRouteFileImporter {
public:
    const ImportResultPtr& importResult() const override { return importResult_; }
    void setImportResult(const ImportResultPtr& v) override { importResult_ = v; }
    const QString& fileName() const override { return fileName_; }
    void setFileName(const QString& v) override { fileName_ = v; }

    QDialog::DialogCode showPreImportDialogs() override { return QDialog::Accepted; }
    void import() override;

private:
    // "ddmm.mmmm" (degrees * 100 + minutes) -> decimal degrees
    static double parseFRWDLongLatString(const QString& s);

    QString fileName_;
    ImportResultPtr importResult_;
};

}  // namespace fr::importers
