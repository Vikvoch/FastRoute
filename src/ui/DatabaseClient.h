// FastRoute: uploads events to the event database website (docs/api.md there). One way only: the token can
// neither read nor delete anything.
#pragma once

#include "core/exporters/DatabaseExporter.h"

#include <QObject>
#include <QPointer>
#include <QUrl>

#include <functional>

class QNetworkAccessManager;
class QNetworkReply;

namespace fr::ui {

class DatabaseClient : public QObject {
    Q_OBJECT
public:
    // `address` is the website, e.g. "https://example.workers.dev".
    DatabaseClient(const QString& address, const QString& token, QObject* parent = nullptr);

    // The website's address without a path; invalid if the token must not be sent there (only HTTPS, or HTTP to
    // this computer).
    static QUrl siteUrl(const QString& address);
    static QUrl eventUrl(const QString& address, const QString& eventId);

    // Tests the address and the token; reports with connected() or failed().
    void check();
    // Reports with progress() and then uploaded() or failed(). Nothing changes on the website before uploaded().
    void upload(const exporters::DatabaseExporter::Upload& upload, bool overwriteDetails);
    // Stops without any further signal.
    void cancel();

signals:
    void connected();
    void progress(qint64 sent, qint64 total);
    void uploaded();
    void failed(const QString& message);

private:
    using Done = std::function<void(const QByteArray&)>;
    // Repeats the request when the connection breaks; a final error is reported with failed().
    void send(const QByteArray& method, const QString& path, const QString& contentType, const QByteArray& body, const Done& done, int attempt = 1);
    void sendFile(size_t index);
    static QString errorText(int status, const QByteArray& body, const QString& networkError);

    QNetworkAccessManager* network_ = nullptr;
    QUrl site_;
    QByteArray token_;
    exporters::DatabaseExporter::Upload upload_;
    QString uploadId_;
    qint64 sent_ = 0;   // of finished files
    qint64 total_ = 0;
    int job_ = 0;       // cancel() makes replies of earlier jobs void
    QPointer<QNetworkReply> reply_;
};

}  // namespace fr::ui
