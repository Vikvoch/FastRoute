// Port of QuickRoute.BusinessEntities.Importers.ImportResult.
#pragma once

#include "core/Fwd.h"
#include "core/importers/ImportError.h"
#include "core/importers/ImportersFwd.h"

#include <QString>

#include <exception>

namespace fr::importers {

class ImportResult {
public:
    bool succeeded() const { return succeeded_; }
    void setSucceeded(bool v) { succeeded_ = v; }

    const RoutePtr& route() const { return route_; }
    void setRoute(const RoutePtr& v) { route_ = v; }

    const LapCollectionPtr& laps() const { return laps_; }
    void setLaps(const LapCollectionPtr& v) { laps_ = v; }

    const QString& errorMessage() const { return errorMessage_; }  // null QString = C# null
    void setErrorMessage(const QString& v) { errorMessage_ = v; }

    ImportError error() const { return error_; }
    void setError(ImportError v) { error_ = v; }

    // C# System.Exception -> std::exception_ptr (nullptr = no exception).
    const std::exception_ptr& exception() const { return exception_; }
    void setException(const std::exception_ptr& v) { exception_ = v; }
    // FastRoute: convenience - message of the stored exception (empty if none).
    QString exceptionMessage() const;

private:
    bool succeeded_ = false;
    RoutePtr route_;
    LapCollectionPtr laps_;
    QString errorMessage_;
    ImportError error_ = ImportError::Succeeded;
    std::exception_ptr exception_;
};

}  // namespace fr::importers
