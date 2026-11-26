// FastRoute: common base of the additional activity file importers (KmlImporter, IgcImporter, NmeaImporter,
// SuuntoSmlImporter, PwxImporter). Not part of the original QuickRoute.
//
// import() reads fileName() (gzip-compressed files are decompressed transparently), calls the pure parser
// parseData() and converts the result to an ImportResult like GPXImporter does (Start/Stop lap per segment).
#pragma once

#include "core/importers/IRouteFileImporter.h"
#include "core/importers/ImportResult.h"
#include "core/importers/ParsedActivity.h"

#include <QByteArray>
#include <QString>

namespace fr::importers {

class ActivityFileImporter : public IRouteFileImporter {
public:
    const ImportResultPtr& importResult() const override { return importResult_; }
    void setImportResult(const ImportResultPtr& v) override { importResult_ = v; }
    const QString& fileName() const override { return fileName_; }
    void setFileName(const QString& v) override { fileName_ = v; }

    QDialog::DialogCode showPreImportDialogs() override { return QDialog::Accepted; }
    void import() override;

    // Parses file contents (already decompressed). Pure function of the data.
    virtual ParsedActivity parseData(const QByteArray& data) const = 0;

private:
    QString fileName_;
    ImportResultPtr importResult_;
};

}  // namespace fr::importers
