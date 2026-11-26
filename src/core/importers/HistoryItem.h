// Port of QuickRoute.BusinessEntities.Importers.Garmin.ANTAgent.HistoryItem.
#pragma once

#include "core/importers/RouteImporterUtil.h"

#include <QString>

namespace fr::importers {

class HistoryItem {
public:
    HistoryItem(const QString& displayName, const QString& id, const QString& fileName) : displayName_(displayName), id_(id), fileName_(fileName) {}

    const QString& displayName() const { return displayName_; }
    void setDisplayName(const QString& v) { displayName_ = v; }
    const QString& id() const { return id_; }
    void setId(const QString& v) { id_ = v; }
    const QString& fileName() const { return fileName_; }
    void setFileName(const QString& v) { fileName_ = v; }

    // "<display name>: yyyy-MM-dd HH:mm:ss" (local time)
    QString toString() const {
        const auto dt = RouteImporterUtil::parseDateTime(id_);
        return displayName_ + QStringLiteral(": ") + (dt ? RouteImporterUtil::formatSortableDateTime(*dt) : id_);
    }

private:
    QString displayName_;
    QString id_;
    QString fileName_;
};

}  // namespace fr::importers
