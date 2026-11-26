#include "core/importers/QuickRouteImporter.h"

#include "core/Document.h"
#include "core/Session.h"
#include "core/SessionCollection.h"
#include "core/importers/ImportResult.h"

namespace fr::importers {

void QuickRouteImporter::import() {
    importResult_ = std::make_shared<ImportResult>();
    const DocumentPtr document = Document::open(fileName_);
    if (document && document->sessions() && document->sessions()->count() > 0) {
        importResult_->setSucceeded(true);
        importResult_->setRoute((*document->sessions())[0]->route());
        importResult_->setLaps((*document->sessions())[0]->laps());
    } else {
        importResult_->setSucceeded(false);
    }
}

}  // namespace fr::importers
