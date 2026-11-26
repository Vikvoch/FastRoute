#include "core/importers/ActivityFileImporter.h"

#include "core/importers/ActivityImportUtil.h"
#include "core/importers/CompressedFile.h"

namespace fr::importers {

void ActivityFileImporter::import() {
    importResult_ = std::make_shared<ImportResult>();
    raiseBeginWork();
    try {
        const QByteArray data = CompressedFile::readFile(fileName_);
        ParsedActivity activity = parseData(data);
        ActivityImportUtil::fillImportResult(activity, *importResult_);
    } catch (...) {
        raiseEndWork();
        throw;
    }
    raiseEndWork();
}

}  // namespace fr::importers
