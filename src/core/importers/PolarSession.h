// Port of QuickRoute.BusinessEntities.Importers.Polar.ProTrainer.PolarSession and PolarPerson.
#pragma once

#include "core/Foundation.h"
#include "core/importers/ImportersFwd.h"
#include "core/importers/RouteImporterUtil.h"

#include <QString>

#include <vector>

namespace fr::importers {

class PolarSession {
public:
    PolarSession(const DateTime& time, const QString& fileName) : fileName_(fileName), time_(time) {}

    const QString& fileName() const { return fileName_; }
    void setFileName(const QString& v) { fileName_ = v; }
    const DateTime& time() const { return time_; }
    void setTime(const DateTime& v) { time_ = v; }

    int compareTo(const PolarSession& other) const { return time_ < other.time_ ? -1 : (other.time_ < time_ ? 1 : 0); }
    QString toString() const { return RouteImporterUtil::formatSortableDateTime(time_); }

private:
    QString fileName_;
    DateTime time_;
};

class PolarPerson {
public:
    PolarPerson(const QString& name, const std::vector<PolarSessionPtr>& sessions) : name_(name), sessions_(sessions) {}

    const QString& name() const { return name_; }
    void setName(const QString& v) { name_ = v; }
    std::vector<PolarSessionPtr>& sessions() { return sessions_; }
    const std::vector<PolarSessionPtr>& sessions() const { return sessions_; }
    void setSessions(const std::vector<PolarSessionPtr>& v) { sessions_ = v; }

    QString toString() const { return QStringLiteral("%1 (%2)").arg(name_).arg(sessions_.size()); }

private:
    QString name_;
    std::vector<PolarSessionPtr> sessions_;
};

}  // namespace fr::importers
