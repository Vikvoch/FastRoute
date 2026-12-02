#include "ui/UpdateChecker.h"

#include "core/ApplicationSettings.h"
#include "core/Strings.h"

#include <QApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QLabel>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QProgressDialog>
#include <QPushButton>
#include <QStandardPaths>
#include <QTextBrowser>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <memory>

namespace fr::ui {

namespace {

constexpr qint64 kMinSecondsBetweenAutomaticChecks = 20 * 3600;
constexpr int kStartupDelayMs = 3000;
constexpr int kRequestTimeoutMs = 15000;

QUrl latestReleaseUrl() {
    const QString overrideUrl = qEnvironmentVariable("FR_UPDATE_URL");
    return QUrl(overrideUrl.isEmpty() ? QString::fromLatin1(update::kLatestReleaseUrl) : overrideUrl);
}

QNetworkRequest makeRequest(const QUrl& url) {
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("FastRoute/") + QApplication::applicationVersion());
    request.setTransferTimeout(kRequestTimeoutMs);
    return request;
}

QString appTitle() { return QStringLiteral("FastRoute"); }

enum class Choice { Close, Install, OpenPage, Skip };

// "New version available" dialog: version, release notes and the actions.
Choice askUser(QWidget* parent, const update::ReleaseInfo& release, bool canInstall) {
    QDialog dialog(parent);
    dialog.setWindowTitle(QObject::tr("New version available"));
    dialog.setWindowFlags(dialog.windowFlags() & ~Qt::WindowContextHelpButtonHint);
    auto* layout = new QVBoxLayout(&dialog);
    QString text = Strings::NewVersionAvailable();
    text.replace(QStringLiteral("QuickRoute"), QStringLiteral("FastRoute")).replace(QStringLiteral("{0}"), release.versionText);
    // The original string has a typo ("avaliable"); the translations do not.
    text.replace(QStringLiteral("avaliable"), QStringLiteral("available"));
    auto* label = new QLabel(text, &dialog);
    QFont f = label->font();
    f.setBold(true);
    label->setFont(f);
    layout->addWidget(label);
    if (!release.notes.isEmpty()) {
        layout->addWidget(new QLabel(Strings::NewVersionFeatures(), &dialog));
        auto* notes = new QTextBrowser(&dialog);
        notes->setOpenExternalLinks(true);
        notes->setMarkdown(release.notes);
        notes->setMinimumSize(420, 160);
        layout->addWidget(notes, 1);
    }
    auto* buttons = new QDialogButtonBox(&dialog);
    Choice choice = Choice::Close;
    auto addButton = [&](const QString& caption, QDialogButtonBox::ButtonRole role, Choice c) {
        QPushButton* b = buttons->addButton(caption, role);
        QObject::connect(b, &QPushButton::clicked, &dialog, [&dialog, &choice, c] {
            choice = c;
            dialog.done(c == Choice::Close ? QDialog::Rejected : QDialog::Accepted);
        });
        return b;
    };
    QPushButton* primary = canInstall ? addButton(QObject::tr("Update now"), QDialogButtonBox::AcceptRole, Choice::Install)
                                      : addButton(QObject::tr("Go to download page"), QDialogButtonBox::AcceptRole, Choice::OpenPage);
    addButton(QObject::tr("Skip this version"), QDialogButtonBox::DestructiveRole, Choice::Skip);
    addButton(QObject::tr("Close"), QDialogButtonBox::RejectRole, Choice::Close);
    primary->setDefault(true);
    primary->setFocus();
    layout->addWidget(buttons);
    dialog.exec();
    return choice;
}

}  // namespace

UpdateChecker::UpdateChecker(const ApplicationSettingsPtr& settings, QWidget* window)
    : QObject(window), settings_(settings), window_(window), network_(new QNetworkAccessManager(this)) {}

bool UpdateChecker::isInstalledCopy() {
    return QFile::exists(QDir(QApplication::applicationDirPath()).filePath(QStringLiteral("unins000.exe")));
}

void UpdateChecker::checkAtStartup() {
    if (!settings_->checkForUpdates()) return;
    const QDateTime last = QDateTime::fromString(settings_->lastUpdateCheck(), Qt::ISODate);
    if (last.isValid() && last.secsTo(QDateTime::currentDateTimeUtc()) < kMinSecondsBetweenAutomaticChecks) return;
    QTimer::singleShot(kStartupDelayMs, this, [this] { check(false); });
}

void UpdateChecker::checkNow() { check(true); }

void UpdateChecker::check(bool interactive) {
    if (busy_) return;
    busy_ = true;
    QNetworkRequest request = makeRequest(latestReleaseUrl());
    request.setRawHeader("Accept", "application/vnd.github+json");
    QNetworkReply* reply = network_->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, interactive] {
        reply->deleteLater();
        busy_ = false;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray body = reply->readAll();
        const auto release = reply->error() == QNetworkReply::NoError ? update::parseRelease(body, update::installerAssetSuffix())
                                                                       : std::nullopt;
        if (!interactive) {
            settings_->setLastUpdateCheck(QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
            settings_->save();
        }
        if (!release) {
            // 404: no release published yet (or the repository is not public).
            if (interactive && status == 404)
                QMessageBox::information(window_, appTitle(), tr("You are using the latest version of FastRoute."));
            else if (interactive)
                QMessageBox::warning(window_, appTitle(), tr("Could not check for updates.") + QStringLiteral("\n\n") +
                                                              (reply->error() != QNetworkReply::NoError ? reply->errorString() : QString()));
            return;
        }
        if (!update::isNewer(*release, QApplication::applicationVersion())) {
            if (interactive) QMessageBox::information(window_, appTitle(), tr("You are using the latest version of FastRoute."));
            return;
        }
        const auto& skipped = settings_->dontRemindAboutVersions();
        if (!interactive && std::find(skipped.begin(), skipped.end(), release->versionText) != skipped.end()) return;
        offerUpdate(*release, interactive);
    });
}

void UpdateChecker::offerUpdate(const update::ReleaseInfo& release, bool interactive) {
    if (!window_) return;
    // Automatic check: wait until the user is not in the middle of a dialog.
    if (!interactive && QApplication::activeModalWidget()) {
        QTimer::singleShot(5000, this, [this, release] { offerUpdate(release, false); });
        return;
    }
#ifdef Q_OS_WIN
    const bool canInstall = isInstalledCopy() && !release.installerUrl.isEmpty();
#else
    const bool canInstall = false;
#endif
    switch (askUser(window_, release, canInstall)) {
    case Choice::Install: downloadAndInstall(release); break;
    case Choice::OpenPage: QDesktopServices::openUrl(release.pageUrl); break;
    case Choice::Skip: {
        auto& skipped = settings_->dontRemindAboutVersions();
        if (std::find(skipped.begin(), skipped.end(), release.versionText) == skipped.end()) skipped.push_back(release.versionText);
        settings_->save();
        break;
    }
    case Choice::Close: break;
    }
}

void UpdateChecker::downloadAndInstall(const update::ReleaseInfo& release) {
    const QString dir = QDir::temp().filePath(QStringLiteral("FastRoute-update"));
    QDir().mkpath(dir);
    const QString fileName = QDir(dir).filePath(QFileInfo(release.installerName).fileName());
    auto file = std::make_shared<QFile>(fileName);
    if (!file->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QMessageBox::warning(window_, appTitle(), tr("The update could not be downloaded.") + QStringLiteral("\n\n") + file->errorString());
        return;
    }

    auto* progress = new QProgressDialog(tr("Downloading update..."), tr("Cancel"), 0, 0, window_);
    progress->setWindowTitle(appTitle());
    progress->setWindowModality(Qt::WindowModal);
    progress->setMinimumDuration(0);
    progress->setAutoClose(false);
    progress->setAutoReset(false);

    QNetworkRequest request = makeRequest(release.installerUrl);
    request.setTransferTimeout(60000);  // stalled transfer, not the total time
    QNetworkReply* reply = network_->get(request);
    connect(reply, &QNetworkReply::readyRead, this, [reply, file] { file->write(reply->readAll()); });
    connect(reply, &QNetworkReply::downloadProgress, progress, [progress](qint64 received, qint64 total) {
        if (total > 0) {
            progress->setMaximum(static_cast<int>(total / 1024));
            progress->setValue(static_cast<int>(received / 1024));
        }
    });
    connect(progress, &QProgressDialog::canceled, reply, &QNetworkReply::abort);
    connect(reply, &QNetworkReply::finished, this, [this, reply, file, progress, fileName, release] {
        reply->deleteLater();
        progress->deleteLater();
        file->write(reply->readAll());
        file->close();
        const bool canceled = reply->error() == QNetworkReply::OperationCanceledError;
        QString error;
        if (reply->error() != QNetworkReply::NoError) {
            error = reply->errorString();
        } else {
            QFile check(fileName);
            if (!check.open(QIODevice::ReadOnly) || check.read(2) != "MZ") error = QStringLiteral("Invalid installer file.");
        }
        progress->close();
        if (!error.isEmpty()) {
            QFile::remove(fileName);
            if (!canceled) QMessageBox::warning(window_, appTitle(), tr("The update could not be downloaded.") + QStringLiteral("\n\n") + error);
            return;
        }
        if (!launchInstaller(fileName)) {
            QFile::remove(fileName);
            QDesktopServices::openUrl(release.pageUrl);
        }
    });
}

bool UpdateChecker::launchInstaller(const QString& fileName) {
    // Close the main window first: it asks to save a changed document, and the user may cancel.
    if (!window_ || !window_->close()) return true;  // canceled: keep the downloaded installer, nothing to do
    // Same install mode as the running copy; the installer reuses the language chosen at installation.
    const QString localAppData = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    const bool perUser = !localAppData.isEmpty() &&
                         QDir::cleanPath(QApplication::applicationDirPath()).startsWith(QDir::cleanPath(localAppData), Qt::CaseInsensitive);
    const QStringList args = {QStringLiteral("/SILENT"), QStringLiteral("/SP-"), QStringLiteral("/SUPPRESSMSGBOXES"),
                              QStringLiteral("/NOCANCEL"), QStringLiteral("/NORESTART"), QStringLiteral("/CLOSEAPPLICATIONS"),
                              perUser ? QStringLiteral("/CURRENTUSER") : QStringLiteral("/ALLUSERS")};
    return QProcess::startDetached(fileName, args);
}

}  // namespace fr::ui
