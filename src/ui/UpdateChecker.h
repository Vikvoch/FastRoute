// FastRoute: checks GitHub Releases for a newer FastRoute and offers to install it.
//
// The check itself is platform-neutral. Installing is Windows-only for now: an installed copy downloads the
// new installer and runs it silently, which closes FastRoute, updates it and starts it again. A portable
// copy (and other platforms) only offers to open the release page.
//
// FR_UPDATE_URL (environment) replaces the GitHub API URL, for testing with a local server.
#pragma once

#include "core/Fwd.h"
#include "core/UpdateInfo.h"

#include <QObject>
#include <QPointer>

class QNetworkAccessManager;
class QWidget;

namespace fr::ui {

class UpdateChecker : public QObject {
    Q_OBJECT
public:
    // `window` is the main window: dialogs are shown over it, and it is closed before the installer runs.
    UpdateChecker(const ApplicationSettingsPtr& settings, QWidget* window);

    // Automatic check shortly after startup: at most once a day, only if enabled in the settings, silent
    // on errors and when the user skipped the offered version.
    void checkAtStartup();
    // Help menu "Check for updates": always reports the result.
    void checkNow();

    // True if this copy was installed by the installer (it has an uninstaller next to it).
    static bool isInstalledCopy();

private:
    void check(bool interactive);
    void offerUpdate(const update::ReleaseInfo& release, bool interactive);
    void downloadAndInstall(const update::ReleaseInfo& release);
    bool launchInstaller(const QString& fileName);

    ApplicationSettingsPtr settings_;
    QPointer<QWidget> window_;
    QNetworkAccessManager* network_ = nullptr;
    bool busy_ = false;
};

}  // namespace fr::ui
