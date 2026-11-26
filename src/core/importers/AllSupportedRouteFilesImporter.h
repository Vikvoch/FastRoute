// FastRoute (not in the original QuickRoute): importer behind the "All supported route files" entry at the top
// of SupportedImportFormatManager::getSupportedRouteFileFormats(). It picks the format whose extensions match
// fileName() (a trailing ".gz" is allowed) and delegates everything to that format's importer.
#pragma once

#include "core/importers/IRouteFileImporter.h"
#include "core/importers/ImportersFwd.h"

#include <vector>

namespace fr::importers {

class AllSupportedRouteFilesImporter : public IRouteFileImporter {
public:
    explicit AllSupportedRouteFilesImporter(const std::vector<RouteFileFormatPtr>& formats);
    ~AllSupportedRouteFilesImporter() override;

    const std::vector<RouteFileFormatPtr>& formats() const { return formats_; }

    const ImportResultPtr& importResult() const override;
    void setImportResult(const ImportResultPtr& v) override;
    const QString& fileName() const override { return fileName_; }
    void setFileName(const QString& v) override { fileName_ = v; }

    QDialog::DialogCode showPreImportDialogs() override;
    void import() override;

    // The importer chosen for fileName() (nullptr if no format matches).
    IRouteFileImporterPtr delegateImporter() const;

private:
    // Chooses the delegate for fileName(); throws fr::Exception if the file format is not recognized.
    void selectDelegate();
    void disconnectDelegate();

    std::vector<RouteFileFormatPtr> formats_;
    QString fileName_;
    IRouteFileImporterPtr delegate_;
    ImportResultPtr importResult_;
    size_t beginToken_ = 0, endToken_ = 0, progressToken_ = 0;
};

}  // namespace fr::importers
