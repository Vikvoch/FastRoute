// Port of QuickRoute.BusinessEntities.Importers.Polar.ProTrainer.PolarProTrainerImporter.
// Lists the GPX files below "<ProTrainer folder>\<person>\<numeric folder>\*.gpx" and imports the selected one
// with GPXImporter.
#pragma once

#include "core/importers/IGPSDeviceImporter.h"
#include "core/importers/ImportersFwd.h"

#include <QDir>
#include <QStringList>

#include <vector>

namespace fr::importers {

class PolarProTrainerImporter : public IGPSDeviceImporter {
public:
    const QStringList& paths() const { return paths_; }
    void setPaths(const QStringList& v) { paths_ = v; }

    const ImportResultPtr& importResult() const override { return importResult_; }
    void setImportResult(const ImportResultPtr& v) override { importResult_ = v; }

    bool isConnected() const override;
    bool cachedDataExists() const override { return isConnected(); }
    QString deviceName() const override { return QStringLiteral("Polar ProTrainer"); }

    QDialog::DialogCode showPreImportDialogs() override;
    void import() override;
    void refresh() override {}

    // FastRoute: non-interactive access (used by showPreImportDialogs).
    std::vector<PolarPersonPtr> getPersons() const;
    const PolarSessionPtr& sessionToImport() const { return sessionToImport_; }
    void setSessionToImport(const PolarSessionPtr& v) { sessionToImport_ = v; }

private:
    static std::vector<PolarPersonPtr> getPersons(const QFileInfoList& personDirectories);
    static PolarSessionPtr createPersonSessionFromFile(const QString& fileName);

    QStringList paths_;
    PolarSessionPtr sessionToImport_;
    ImportResultPtr importResult_;
};

}  // namespace fr::importers
