#include "core/importers/AllSupportedRouteFilesImporter.h"

#include "core/Foundation.h"
#include "core/Strings.h"
#include "core/importers/ImportResult.h"
#include "core/importers/RouteFileFormat.h"
#include "core/importers/SupportedImportFormatManager.h"

#include <QFileInfo>

namespace fr::importers {

AllSupportedRouteFilesImporter::AllSupportedRouteFilesImporter(const std::vector<RouteFileFormatPtr>& formats) : formats_(formats) {}

AllSupportedRouteFilesImporter::~AllSupportedRouteFilesImporter() { disconnectDelegate(); }

const ImportResultPtr& AllSupportedRouteFilesImporter::importResult() const { return delegate_ ? delegate_->importResult() : importResult_; }

void AllSupportedRouteFilesImporter::setImportResult(const ImportResultPtr& v) {
    if (delegate_)
        delegate_->setImportResult(v);
    else
        importResult_ = v;
}

IRouteFileImporterPtr AllSupportedRouteFilesImporter::delegateImporter() const {
    const auto format = SupportedImportFormatManager::findRouteFileFormat(fileName_, formats_);
    return format ? format->importer() : nullptr;
}

void AllSupportedRouteFilesImporter::disconnectDelegate() {
    if (!delegate_) return;
    delegate_->beginWork.disconnect(beginToken_);
    delegate_->endWork.disconnect(endToken_);
    delegate_->workProgress.disconnect(progressToken_);
    delegate_.reset();
}

void AllSupportedRouteFilesImporter::selectDelegate() {
    const IRouteFileImporterPtr importer = delegateImporter();
    if (!importer) {
        disconnectDelegate();
        importResult_ = std::make_shared<ImportResult>();
        throw Exception(format(Strings::UnrecognizedFileFormat(), QFileInfo(fileName_).fileName()));
    }
    if (importer != delegate_) {
        disconnectDelegate();
        delegate_ = importer;
        beginToken_ = delegate_->beginWork.connect([this](IRouteImporter*) { raiseBeginWork(); });
        endToken_ = delegate_->endWork.connect([this](IRouteImporter*) { raiseEndWork(); });
        progressToken_ = delegate_->workProgress.connect([this](IRouteImporter*, const WorkProgressEventArgs& e) { workProgress(this, e); });
    }
    delegate_->setFileName(fileName_);
}

QDialog::DialogCode AllSupportedRouteFilesImporter::showPreImportDialogs() {
    // Unrecognized formats are reported by import() (which callers wrap in try/catch, like the original UI).
    if (!delegateImporter()) return QDialog::Accepted;
    selectDelegate();
    return delegate_->showPreImportDialogs();
}

void AllSupportedRouteFilesImporter::import() {
    selectDelegate();
    delegate_->import();
}

}  // namespace fr::importers
