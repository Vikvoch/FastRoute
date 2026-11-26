// Port of QuickRoute.BusinessEntities.Exporters.KmlMultipleFilesExporter: several QuickRoute files (same event)
// exported to one KMZ with one colored route / replay per file (mass start, lap restart).
#pragma once

#include "core/Fwd.h"
#include "core/exporters/KmlMultipleFileExporterProperties.h"
#include "core/exporters/KmlProperties.h"

#include <QColor>
#include <QStringList>

class QIODevice;

namespace fr::exporters {

class KmlMultipleFilesExporter {
public:
    KmlMultipleFilesExporter(const QStringList& fileNames, const KmlMultipleFileExporterPropertiesPtr& multipleFileProperties);

    const DocumentPtr& document() const { return document_; }
    const SessionCollectionPtr& sessions() const { return sessions_; }
    const KmlPropertiesPtr& kmlProperties() const { return kmlProperties_; }
    const KmlMultipleFileExporterPropertiesPtr& multipleFileExporterProperties() const { return multipleFileExporterProperties_; }
    void setMultipleFileExporterProperties(const KmlMultipleFileExporterPropertiesPtr& v) { multipleFileExporterProperties_ = v; }
    const QStringList& invalidFileNames() const { return invalidFileNames_; }

    void setRouteLineSettingsForSession(const SessionPtr& session, const QColor& color);
    void exportKmz(QIODevice* stream);

private:
    static std::vector<TimeSpan> getMaxLapTimeDurations(const SessionCollection& sessions);

    DocumentPtr document_;
    SessionCollectionPtr sessions_;
    KmlPropertiesPtr kmlProperties_;
    KmlMultipleFileExporterPropertiesPtr multipleFileExporterProperties_;
    QStringList invalidFileNames_;
};

}  // namespace fr::exporters
