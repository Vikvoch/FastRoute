#include "ui/DatabaseClient.h"

#include <QCoreApplication>
#include <QHostAddress>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>

namespace fr::ui {

namespace {
constexpr int kSilenceTimeoutMs = 60000;  // without any data sent or received
constexpr int kMaxAttempts = 3;
constexpr int kRetryDelayMs = 1500;
}  // namespace

DatabaseClient::DatabaseClient(const QString& address, const QString& token, QObject* parent)
    : QObject(parent), network_(new QNetworkAccessManager(this)), site_(siteUrl(address)), token_(token.trimmed().toLatin1()) {}

QUrl DatabaseClient::siteUrl(const QString& address) {
    const QString text = address.trimmed();
    if (text.isEmpty()) return QUrl();
    QUrl url(text.contains(QStringLiteral("://")) ? text : QStringLiteral("https://") + text);
    const bool local = url.host() == QLatin1String("localhost") || QHostAddress(url.host()).isLoopback();
    if (!url.isValid() || url.host().isEmpty() || !(url.scheme() == QLatin1String("https") || (url.scheme() == QLatin1String("http") && local))) return QUrl();
    QUrl site;
    site.setScheme(url.scheme());
    site.setHost(url.host());
    site.setPort(url.port());
    return site;
}

QUrl DatabaseClient::eventUrl(const QString& address, const QString& eventId) {
    QUrl url = siteUrl(address);
    if (url.isValid()) url.setPath(QStringLiteral("/events/") + eventId);
    return url;
}

QString DatabaseClient::errorText(int status, const QByteArray& body, const QString& networkError) {
    const QString code = QJsonDocument::fromJson(body).object().value(QStringLiteral("error")).toString();
    if (status == 0) return tr("The website could not be reached: %1").arg(networkError);
    if (code == QLatin1String("unauthorized")) return tr("The website does not accept the token. Create a new one in the website's settings.");
    if (code == QLatin1String("storage_full")) return tr("The website's storage is full.");
    if (code.isEmpty()) return tr("There is no event database at this address (%1).").arg(status);
    QString text = tr("The website refused the upload: %1").arg(code);
    const QJsonValue details = QJsonDocument::fromJson(body).object().value(QStringLiteral("details"));
    if (!details.isUndefined() && !details.isNull())
        text += QLatin1Char('\n') + QString::fromUtf8(QJsonDocument(QJsonObject{{"details", details}}).toJson(QJsonDocument::Compact)).left(400);
    return text;
}

void DatabaseClient::send(const QByteArray& method, const QString& path, const QString& contentType, const QByteArray& body, const Done& done, int attempt) {
    // `path` may end with "?query".
    if (!site_.isValid()) {
        emit failed(tr("The website address must start with https://"));
        return;
    }
    QUrl url = site_;
    url.setPath(QStringLiteral("/api/v1/uploads") + path.section(QLatin1Char('?'), 0, 0));
    if (path.contains(QLatin1Char('?'))) url.setQuery(path.section(QLatin1Char('?'), 1));
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("FastRoute/") + QCoreApplication::applicationVersion());
    request.setRawHeader("Authorization", "Bearer " + token_);
    if (!contentType.isEmpty()) request.setHeader(QNetworkRequest::ContentTypeHeader, contentType);
    // The token must not follow a redirect to another site.
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setTransferTimeout(kSilenceTimeoutMs);
    QNetworkReply* reply = network_->sendCustomRequest(request, method, body);
    reply_ = reply;
    const int job = job_;
    if (method == "PUT")
        connect(reply, &QNetworkReply::uploadProgress, this, [this, job](qint64 sent, qint64) {
            if (job == job_) emit progress(sent_ + sent, total_);
        });
    connect(reply, &QNetworkReply::finished, this, [=, this] {
        reply->deleteLater();
        if (job != job_) return;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray answer = reply->readAll();
        // The reply counts only if it arrived complete.
        if (status >= 200 && status < 300 && reply->error() == QNetworkReply::NoError) {
            done(answer);
            return;
        }
        // 422: the file was damaged on the way. 507: full, trying again does not help.
        const bool temporary = status == 0 || status == 422 || status == 429 || (status >= 500 && status != 507);
        if (temporary && attempt < kMaxAttempts) {
            QTimer::singleShot(kRetryDelayMs * attempt, this, [=, this] {
                if (job == job_) send(method, path, contentType, body, done, attempt + 1);
            });
            return;
        }
        emit failed(errorText(status, answer, reply->errorString()));
    });
}

void DatabaseClient::check() {
    cancel();
    // Another page at this address may also answer with 200.
    send("GET", QStringLiteral("/check"), QString(), QByteArray(), [this](const QByteArray& body) {
        if (QJsonDocument::fromJson(body).object().value(QStringLiteral("ok")).toBool()) emit connected();
        else emit failed(errorText(200, QByteArray(), QString()));
    }, kMaxAttempts);
}

void DatabaseClient::upload(const exporters::DatabaseExporter::Upload& upload, bool overwriteDetails) {
    cancel();
    upload_ = upload;
    sent_ = total_ = 0;
    for (const auto& f : upload_.files) total_ += f.data.size();
    QJsonObject manifest = upload_.manifest;
    manifest["overwriteDetails"] = overwriteDetails;
    send("POST", QString(), QStringLiteral("application/json"), QJsonDocument(manifest).toJson(QJsonDocument::Compact), [this](const QByteArray& body) {
        uploadId_ = QJsonDocument::fromJson(body).object().value(QStringLiteral("uploadId")).toString();
        if (uploadId_.isEmpty()) emit failed(errorText(200, QByteArray(), QString()));
        else sendFile(0);
    });
}

void DatabaseClient::sendFile(size_t index) {
    const QString path = QLatin1Char('/') + uploadId_;
    if (index == upload_.files.size()) {
        send("POST", path + QStringLiteral("/commit"), QStringLiteral("application/json"), QByteArray(), [this](const QByteArray&) {
            upload_ = {};
            emit uploaded();
        });
        return;
    }
    const auto& file = upload_.files[index];
    const QString map = file.map > 0 ? QStringLiteral("?map=%1").arg(file.map) : QString();
    send("PUT", path + QStringLiteral("/files/") + file.kind + map, file.contentType, file.data, [this, index](const QByteArray&) {
        sent_ += upload_.files[index].data.size();
        emit progress(sent_, total_);
        sendFile(index + 1);
    });
}

void DatabaseClient::cancel() {
    job_++;
    if (reply_) reply_->abort();
    reply_ = nullptr;
}

}  // namespace fr::ui
