// Port of QuickRoute.BusinessEntities.SessionPerson.
#pragma once

#include <QString>

#include <cstdint>

namespace fr {

class SessionPerson {
public:
    SessionPerson() : name_(QStringLiteral("")), club_(QStringLiteral("")) {}

    const QString& name() const { return name_; }
    void setName(const QString& v) { name_ = v; }
    const QString& club() const { return club_; }
    void setClub(const QString& v) { club_ = v; }
    uint32_t id() const { return id_; }
    void setId(uint32_t v) { id_ = v; }

    QString toString() const { return name_ + (!club_.isEmpty() ? (QStringLiteral(", ") + club_) : QString()); }

private:
    QString name_;
    QString club_;
    uint32_t id_ = 0;
};

}  // namespace fr
