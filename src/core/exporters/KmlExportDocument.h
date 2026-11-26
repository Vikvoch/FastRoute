// Port of QuickRoute.BusinessEntities.Exporters.KmlExportDocument (a document to include in a KML export; either
// an open document or a file that is opened lazily).
#pragma once

#include "core/Fwd.h"
#include "core/exporters/ImageExporter.h"

#include <QString>

namespace fr::exporters {

class KmlExportDocument;
using KmlExportDocumentPtr = std::shared_ptr<KmlExportDocument>;

class KmlExportDocument {
public:
    KmlExportDocument(const QString& fileName, const ImageExporterPropertiesPtr& imageExporterProperties);
    KmlExportDocument(const DocumentPtr& document, const ImageExporterPtr& imageExporter);
    KmlExportDocument(const DocumentPtr& document, const SessionCollectionPtr& sessions, const ImageExporterPtr& imageExporter);

    const DocumentPtr& document();
    const SessionCollectionPtr& sessions();
    const ImageExporterPtr& imageExporter();
    // IDisposable.Dispose: releases a lazily opened document.
    void dispose();

private:
    enum class KmlExportDocumentType { Document, File };
    void initDocumentAndSessions();
    void initImageExporter();

    DocumentPtr document_;
    SessionCollectionPtr sessions_;
    ImageExporterPtr imageExporter_;
    QString fileName_;
    KmlExportDocumentType type_;
    ImageExporterPropertiesPtr imageExporterProperties_;
};

}  // namespace fr::exporters
