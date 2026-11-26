// Port of QuickRoute.BusinessEntities.PublishMapSettingsItem (only persisted; DOMA publishing itself is out of scope).
#pragma once

#include "core/Fwd.h"

#include <QJsonObject>
#include <QString>

namespace fr {

class PublishMapSettingsItem {
public:
    const QString& webServiceURL() const { return webServiceURL_; }
    void setWebServiceURL(const QString& v) { webServiceURL_ = v; }
    const QString& username() const { return username_; }
    void setUsername(const QString& v) { username_ = v; }
    const QString& password() const { return password_; }
    void setPassword(const QString& v) { password_ = v; }

    QJsonObject toJson() const {
        QJsonObject o;
        o["webServiceURL"] = webServiceURL_;
        o["username"] = username_;
        o["password"] = password_;
        return o;
    }
    static PublishMapSettingsItemPtr fromJson(const QJsonObject& o) {
        auto p = std::make_shared<PublishMapSettingsItem>();
        p->webServiceURL_ = o.value("webServiceURL").toString();
        p->username_ = o.value("username").toString();
        p->password_ = o.value("password").toString();
        return p;
    }

private:
    QString webServiceURL_;
    QString username_;
    QString password_;
};

}  // namespace fr
