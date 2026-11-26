// Port of QuickRoute.BusinessEntities.Importers.RouteFileFormat.
#pragma once

#include "core/importers/FileFormat.h"
#include "core/importers/IRouteFileImporter.h"
#include "core/importers/ImportersFwd.h"

namespace fr::importers {

class RouteFileFormat : public FileFormat {
public:
    RouteFileFormat(const QString& fileFilter, const IRouteFileImporterPtr& importer) : FileFormat(fileFilter), importer_(importer) {}

    const IRouteFileImporterPtr& importer() const { return importer_; }
    void setImporter(const IRouteFileImporterPtr& v) { importer_ = v; }

private:
    IRouteFileImporterPtr importer_;
};

}  // namespace fr::importers
