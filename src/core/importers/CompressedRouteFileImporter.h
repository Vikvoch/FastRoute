// FastRoute (not in the original QuickRoute): decorator that makes any IRouteFileImporter accept gzip-compressed
// files (e.g. "activity.gpx.gz", "ride.fit.gz"). If the file starts with the gzip magic bytes it is decompressed
// into a temporary directory (keeping the file name without ".gz") and the wrapped importer reads that file.
// Events of the wrapped importer are re-raised with this decorator as sender; importResult() is the wrapped
// importer's result.
#pragma once

#include "core/importers/IRouteFileImporter.h"
#include "core/importers/ImportersFwd.h"

#include <QTemporaryDir>

#include <memory>

namespace fr::importers {

class CompressedRouteFileImporter : public IRouteFileImporter {
public:
    explicit CompressedRouteFileImporter(const IRouteFileImporterPtr& inner);
    ~CompressedRouteFileImporter() override;

    const IRouteFileImporterPtr& inner() const { return inner_; }

    const ImportResultPtr& importResult() const override { return inner_->importResult(); }
    void setImportResult(const ImportResultPtr& v) override { inner_->setImportResult(v); }
    const QString& fileName() const override { return fileName_; }
    void setFileName(const QString& v) override { fileName_ = v; }

    QDialog::DialogCode showPreImportDialogs() override;
    void import() override;

private:
    // Decompresses fileName() if necessary and passes the file to read to the wrapped importer.
    void prepare();
    void cleanUp();

    IRouteFileImporterPtr inner_;
    QString fileName_;
    QString preparedFileName_;
    std::unique_ptr<QTemporaryDir> tempDir_;
    size_t beginToken_ = 0, endToken_ = 0, progressToken_ = 0;
};

}  // namespace fr::importers
