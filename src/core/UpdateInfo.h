// FastRoute: release information for the update check (no counterpart in QuickRoute, whose version check
// used its own web service).
//
// Releases are published on GitHub. Each release is tagged "v<major>.<minor>.<patch>" and carries the
// installer and the portable ZIP as assets named per platform, e.g.
//   FastRoute-1.2.0-windows-Setup.exe, FastRoute-1.2.0-windows-portable.zip
#pragma once

#include <QByteArray>
#include <QString>
#include <QUrl>
#include <QVersionNumber>

#include <optional>

namespace fr::update {

inline constexpr const char* kRepositoryUrl = "https://github.com/Vikvoch/FastRoute";
// GitHub REST API: the latest published (non-draft, non-prerelease) release.
inline constexpr const char* kLatestReleaseUrl = "https://api.github.com/repos/Vikvoch/FastRoute/releases/latest";
// Asset name endings of this platform's installer (empty if there is none for this platform).
QString installerAssetSuffix();

struct ReleaseInfo {
    QVersionNumber version;
    QString versionText;  // "1.2.0" (tag without the leading "v")
    QString notes;        // release description (Markdown), may be empty
    QUrl pageUrl;         // the release's web page
    QUrl installerUrl;    // download URL of this platform's installer; empty if the release has none
    QString installerName;
};

// Parses the JSON of a GitHub "release" object. Returns nullopt if it is not a valid release
// (no "tag_name" with a version number). `assetSuffix` selects the installer asset (case-insensitive).
std::optional<ReleaseInfo> parseRelease(const QByteArray& json, const QString& assetSuffix);

// True if `release` is newer than `current` ("1.0.0").
bool isNewer(const ReleaseInfo& release, const QString& current);

}  // namespace fr::update
