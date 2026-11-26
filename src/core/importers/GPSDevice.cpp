#include "core/importers/GPSDevice.h"

#include "core/Strings.h"

namespace fr::importers {

QString GPSDevice::toString() const {
    if (!importer_) return QStringLiteral("QuickRoute.BusinessEntities.Importers.GPSDevice");
    if (!importer_->isConnected() && importer_->cachedDataExists())
        return QStringLiteral("%1 (%2)").arg(importer_->deviceName(), Strings::NotConnected());
    return importer_->deviceName();
}

}  // namespace fr::importers
