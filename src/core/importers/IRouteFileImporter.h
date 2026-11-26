// Port of QuickRoute.BusinessEntities.Importers.IRouteFileImporter.
#pragma once

#include "core/importers/IRouteImporter.h"

#include <QString>

namespace fr::importers {

class IRouteFileImporter : public IRouteImporter {
public:
    virtual const QString& fileName() const = 0;
    virtual void setFileName(const QString& v) = 0;
};

}  // namespace fr::importers
