// Port of QuickRoute.BusinessEntities.Importers.IRouteImporter.
//
// Usage (like AddSessionsForm.Import in the original):
//   importer->beginWork.connect(...); importer->endWork.connect(...); importer->workProgress.connect(...);
//   if (importer->showPreImportDialogs() != QDialog::Accepted) return;
//   try { importer->import(); } catch (const std::exception& e) { ... importResult()->setSucceeded(false) ... }
//   if (importer->importResult()->succeeded()) use importResult()->route() / laps();
#pragma once

#include "core/Event.h"
#include "core/importers/ImportResult.h"
#include "core/importers/ImportersFwd.h"
#include "core/importers/WorkProgressEventArgs.h"

#include <QDialog>

namespace fr::importers {

class IRouteImporter {
public:
    virtual ~IRouteImporter() = default;

    virtual const ImportResultPtr& importResult() const = 0;
    virtual void setImportResult(const ImportResultPtr& v) = 0;

    // C# events (sender, EventArgs) -> sender pointer only.
    Event<IRouteImporter*> beginWork;
    Event<IRouteImporter*> endWork;
    Event<IRouteImporter*, const WorkProgressEventArgs&> workProgress;

    // C# DialogResult.OK -> QDialog::Accepted, DialogResult.Cancel -> QDialog::Rejected.
    virtual QDialog::DialogCode showPreImportDialogs() = 0;

    // Creates a new ImportResult (importResult() is non-null afterwards). May throw (fr::Exception or
    // std::exception) like the original; callers catch and mark the result as failed.
    virtual void import() = 0;

protected:
    // Helpers for implementations (C# "if (this.BeginWork != null) this.BeginWork(this, new EventArgs())").
    void raiseBeginWork() { beginWork(this); }
    void raiseEndWork() { endWork(this); }
    void raiseWorkProgress(double percentCompleted) { workProgress(this, WorkProgressEventArgs(percentCompleted)); }
};

}  // namespace fr::importers
