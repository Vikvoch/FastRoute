#include "ui/dialogs/FileLoader.h"

#include <QFile>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

namespace fr::ui {

FileLoader::FileLoader(const QString& fileNameOrUrl, QObject* parent) : QObject(parent), fileNameOrUrl_(fileNameOrUrl) {}

FileLoader::~FileLoader() { dispose(); }

bool FileLoader::isWellFormedAbsoluteUrl(const QString& s) {
    const QUrl url(s, QUrl::StrictMode);
    // A scheme of one letter is a Windows drive letter, not an url.
    return url.isValid() && !url.isRelative() && url.scheme().size() > 1 && !url.isLocalFile();
}

void FileLoader::load() {
    if (QFileInfo(fileNameOrUrl_).isFile()) {
        loadFromDisk(fileNameOrUrl_);
    } else if (isWellFormedAbsoluteUrl(fileNameOrUrl_)) {
        loadFromUrl(fileNameOrUrl_);
    } else {
        emit error(ErrorEventArgs{QStringLiteral("Not a file or url."), SourceType::Unknown});
    }
}

void FileLoader::loadFromDisk(const QString& fileName) {
    QFile file(fileName);
    if (!file.open(QIODevice::ReadOnly)) {
        emit error(ErrorEventArgs{file.errorString(), SourceType::Disk});
        return;
    }
    const QByteArray data = file.readAll();
    emit loaded(LoadedEventArgs{data, SourceType::Disk});
}

void FileLoader::loadFromUrl(const QString& url) {
    if (!network_) network_ = new QNetworkAccessManager(this);
    QNetworkRequest request{QUrl(url)};
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    reply_ = network_->get(request);
    QNetworkReply* reply = reply_;
    connect(reply, &QNetworkReply::downloadProgress, this, [this](qint64 received, qint64 total) {
        DownloadProgressChangedEventArgs e;
        e.bytesReceived = received;
        e.totalBytesToReceive = total;
        e.progressPercentage = total > 0 ? static_cast<int>(100 * received / total) : 0;
        emit progressChanged(e);
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        if (reply_ == reply) reply_ = nullptr;
        reply->deleteLater();
        if (reply->error() == QNetworkReply::OperationCanceledError) return;  // e.Cancelled
        if (reply->error() != QNetworkReply::NoError) {
            emit error(ErrorEventArgs{reply->errorString(), SourceType::Url});
            return;
        }
        emit loaded(LoadedEventArgs{reply->readAll(), SourceType::Url});
    });
}

void FileLoader::dispose() {
    if (reply_) {
        QNetworkReply* r = reply_;
        reply_ = nullptr;
        r->abort();
    }
}

}  // namespace fr::ui
