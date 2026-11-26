#include "core/importers/CompressedRouteFileImporter.h"

#include "core/Foundation.h"
#include "core/importers/CompressedFile.h"

#include <QFile>
#include <QFileInfo>

namespace fr::importers {

CompressedRouteFileImporter::CompressedRouteFileImporter(const IRouteFileImporterPtr& inner) : inner_(inner) {
    beginToken_ = inner_->beginWork.connect([this](IRouteImporter*) { raiseBeginWork(); });
    endToken_ = inner_->endWork.connect([this](IRouteImporter*) { raiseEndWork(); });
    progressToken_ = inner_->workProgress.connect([this](IRouteImporter*, const WorkProgressEventArgs& e) { workProgress(this, e); });
}

CompressedRouteFileImporter::~CompressedRouteFileImporter() {
    inner_->beginWork.disconnect(beginToken_);
    inner_->endWork.disconnect(endToken_);
    inner_->workProgress.disconnect(progressToken_);
}

void CompressedRouteFileImporter::prepare() {
    if (preparedFileName_ == fileName_ && !preparedFileName_.isEmpty()) return;
    cleanUp();
    QByteArray magic;
    {
        QFile file(fileName_);
        if (file.open(QIODevice::ReadOnly)) magic = file.read(2);
    }
    if (!CompressedFile::isGzip(magic)) {
        inner_->setFileName(fileName_);
    } else {
        const QByteArray data = CompressedFile::readFile(fileName_);  // decompresses
        tempDir_ = std::make_unique<QTemporaryDir>();
        if (!tempDir_->isValid()) throw Exception(QStringLiteral("Could not create a temporary directory."));
        QString name = CompressedFile::stripGzExtension(QFileInfo(fileName_).fileName());
        if (name.isEmpty()) name = QStringLiteral("route");
        const QString tempFileName = tempDir_->filePath(name);
        QFile out(tempFileName);
        if (!out.open(QIODevice::WriteOnly) || out.write(data) != data.size())
            throw Exception(QStringLiteral("Could not write temporary file %1.").arg(tempFileName));
        out.close();
        inner_->setFileName(tempFileName);
    }
    preparedFileName_ = fileName_;
}

void CompressedRouteFileImporter::cleanUp() {
    tempDir_.reset();
    preparedFileName_.clear();
}

QDialog::DialogCode CompressedRouteFileImporter::showPreImportDialogs() {
    prepare();
    return inner_->showPreImportDialogs();
}

void CompressedRouteFileImporter::import() {
    prepare();
    try {
        inner_->import();
    } catch (...) {
        cleanUp();
        throw;
    }
    cleanUp();
}

}  // namespace fr::importers
