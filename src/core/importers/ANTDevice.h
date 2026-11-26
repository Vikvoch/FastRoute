// Port of QuickRoute.BusinessEntities.Importers.Garmin.ANTAgent.ANTDevice.
// Reads "<path>GarminDevice.XML" and the activities of "<path>History\*.TCX".
#pragma once

#include "core/importers/ImportersFwd.h"

#include <QString>

#include <vector>

namespace fr::importers {

class ANTDevice {
public:
    // path ends with a directory separator. Throws fr::Exception if GarminDevice.XML can't be read.
    explicit ANTDevice(const QString& path);

    const QString& displayName() const { return displayName_; }
    void setDisplayName(const QString& v) { displayName_ = v; }
    const QString& id() const { return id_; }
    void setId(const QString& v) { id_ = v; }
    std::vector<HistoryItemPtr>& historyItems() { return historyItems_; }
    const std::vector<HistoryItemPtr>& historyItems() const { return historyItems_; }
    void setHistoryItems(const std::vector<HistoryItemPtr>& v) { historyItems_ = v; }

private:
    QString id_;
    QString displayName_;
    std::vector<HistoryItemPtr> historyItems_;
};

}  // namespace fr::importers
