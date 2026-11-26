#include "core/exporters/KmlExportDocument.h"

#include "core/Document.h"

namespace fr::exporters {

KmlExportDocument::KmlExportDocument(const QString& fileName, const ImageExporterPropertiesPtr& imageExporterProperties)
    : fileName_(fileName), type_(KmlExportDocumentType::File), imageExporterProperties_(imageExporterProperties) {}

KmlExportDocument::KmlExportDocument(const DocumentPtr& document, const ImageExporterPtr& imageExporter)
    : document_(document), sessions_(document->sessions()), imageExporter_(imageExporter), type_(KmlExportDocumentType::Document) {}

KmlExportDocument::KmlExportDocument(const DocumentPtr& document, const SessionCollectionPtr& sessions, const ImageExporterPtr& imageExporter)
    : document_(document), sessions_(sessions), imageExporter_(imageExporter), type_(KmlExportDocumentType::Document) {}

const DocumentPtr& KmlExportDocument::document() {
    initDocumentAndSessions();
    return document_;
}

const SessionCollectionPtr& KmlExportDocument::sessions() {
    initDocumentAndSessions();
    return sessions_;
}

const ImageExporterPtr& KmlExportDocument::imageExporter() {
    initImageExporter();
    return imageExporter_;
}

void KmlExportDocument::dispose() {
    if (type_ == KmlExportDocumentType::File) {
        document_.reset();
        sessions_.reset();
    }
}

void KmlExportDocument::initDocumentAndSessions() {
    if (type_ == KmlExportDocumentType::File && !document_) {
        document_ = Document::open(fileName_);
        if (document_) {
            document_->initialize();
            sessions_ = document_->sessions();
        }
    }
}

void KmlExportDocument::initImageExporter() {
    if (!imageExporter_) {
        initDocumentAndSessions();
        imageExporter_ = std::make_shared<ImageExporter>(document(), sessions());
        imageExporter_->setProperties(imageExporterProperties_);
    }
}

}  // namespace fr::exporters
