// Port of QuickRoute.BusinessEntities.SessionInfo.
#pragma once

#include "core/Fwd.h"
#include "core/SessionPerson.h"

#include <QString>

namespace fr {

class SessionInfo {
public:
    const SessionPersonPtr& person() const { return person_; }
    void setPerson(const SessionPersonPtr& v) { person_ = v; }
    const QString& description() const { return description_; }
    void setDescription(const QString& v) { description_ = v; }

private:
    SessionPersonPtr person_ = std::make_shared<SessionPerson>();
    QString description_ = QStringLiteral("");
};

}  // namespace fr
