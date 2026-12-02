#include "core/UpdateInfo.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace fr::update {

QString installerAssetSuffix() {
#ifdef Q_OS_WIN
    return QStringLiteral("-windows-Setup.exe");
#else
    return QString();
#endif
}

std::optional<ReleaseInfo> parseRelease(const QByteArray& json, const QString& assetSuffix) {
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isObject()) return std::nullopt;
    const QJsonObject o = doc.object();
    QString tag = o.value(QStringLiteral("tag_name")).toString().trimmed();
    if (tag.startsWith(QLatin1Char('v'), Qt::CaseInsensitive)) tag.remove(0, 1);
    qsizetype suffixIndex = 0;
    const QVersionNumber version = QVersionNumber::fromString(tag, &suffixIndex);
    if (version.isNull() || suffixIndex != tag.size()) return std::nullopt;

    ReleaseInfo r;
    r.version = version;
    r.versionText = tag;
    r.notes = o.value(QStringLiteral("body")).toString().trimmed();
    r.pageUrl = QUrl(o.value(QStringLiteral("html_url")).toString());
    if (!assetSuffix.isEmpty()) {
        for (const QJsonValue& v : o.value(QStringLiteral("assets")).toArray()) {
            const QJsonObject a = v.toObject();
            const QString name = a.value(QStringLiteral("name")).toString();
            if (!name.endsWith(assetSuffix, Qt::CaseInsensitive)) continue;
            const QUrl url(a.value(QStringLiteral("browser_download_url")).toString());
            if (!url.isValid() || url.isRelative()) continue;
            r.installerUrl = url;
            r.installerName = name;
            break;
        }
    }
    return r;
}

bool isNewer(const ReleaseInfo& release, const QString& current) {
    return QVersionNumber::compare(release.version, QVersionNumber::fromString(current)) > 0;
}

}  // namespace fr::update
