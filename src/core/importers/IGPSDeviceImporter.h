// Port of QuickRoute.BusinessEntities.Importers.IGPSDeviceImporter.
#pragma once

#include "core/importers/IRouteImporter.h"

#include <QString>

namespace fr::importers {

class IGPSDeviceImporter : public IRouteImporter {
public:
    virtual bool isConnected() const = 0;
    virtual bool cachedDataExists() const = 0;
    virtual QString deviceName() const = 0;
    virtual void refresh() = 0;
};

}  // namespace fr::importers
