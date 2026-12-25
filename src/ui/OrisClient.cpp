#include "ui/OrisClient.h"

#include <QCoreApplication>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

#include <memory>

namespace fr::ui {

namespace {
constexpr int kRequestTimeoutMs = 15000;
}

OrisClient::OrisClient(QObject* parent) : QObject(parent), network_(new QNetworkAccessManager(this)) {}

void OrisClient::get(const QString& query, const std::function<void(const QByteArray&)>& done) {
    const QString overrideUrl = qEnvironmentVariable("FR_ORIS_URL");
    QUrl url(overrideUrl.isEmpty() ? QStringLiteral("https://oris.ceskyorientak.cz/API/") : overrideUrl);
    url.setQuery(QStringLiteral("format=json&") + query);
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("FastRoute/") + QCoreApplication::applicationVersion());
    request.setTransferTimeout(kRequestTimeoutMs);
    QNetworkReply* reply = network_->get(request);
    connect(reply, &QNetworkReply::finished, this, [reply, done] {
        reply->deleteLater();
        done(reply->error() == QNetworkReply::NoError ? reply->readAll() : QByteArray());
    });
}

void OrisClient::getEvent(const QString& id, const std::function<void(const std::optional<oris::Event>&)>& done) {
    if (const auto it = loaded_.constFind(id); it != loaded_.constEnd()) {
        done(*it);
        return;
    }
    get(QStringLiteral("method=getEvent&id=") + QString::fromLatin1(QUrl::toPercentEncoding(id)), [this, id, done](const QByteArray& body) {
        const auto event = oris::parseEvent(body);
        if (event) loaded_.insert(id, *event);
        done(event);
    });
}

void OrisClient::getEvents(const QStringList& ids, const std::function<void(const QHash<QString, oris::Event>&)>& done) {
    if (ids.isEmpty()) {
        done({});
        return;
    }
    struct State {
        QHash<QString, oris::Event> events;
        qsizetype pending = 0;
    };
    auto state = std::make_shared<State>();
    state->pending = ids.size();
    for (const QString& id : ids) {
        getEvent(id, [state, id, done](const std::optional<oris::Event>& event) {
            if (event) state->events.insert(id, *event);
            if (--state->pending == 0) done(state->events);
        });
    }
}

void OrisClient::loadEvent(const QString& id) {
    getEvent(id, [this](const std::optional<oris::Event>& event) {
        if (event) emit eventLoaded(*event);
        else emit loadFailed();
    });
}

void OrisClient::loadResult(const QString& eventId, const QString& registration, const QString& className) {
    const auto report = [this, eventId, registration, className](const QByteArray& body) {
        emit resultLoaded(eventId, oris::parseResult(body, registration, className));
    };
    if (const auto it = results_.constFind(eventId); it != results_.constEnd()) {
        report(*it);
        return;
    }
    get(QStringLiteral("method=getEventResults&eventid=") + QString::fromLatin1(QUrl::toPercentEncoding(eventId)), [this, eventId, report](const QByteArray& body) {
        if (body.isEmpty()) {
            emit loadFailed();
            return;
        }
        results_.insert(eventId, body);
        report(body);
    });
}

void OrisClient::forget(const QString& id) {
    loaded_.remove(id);
    results_.remove(id);
}

void OrisClient::findEvents(const QDate& date, const LongLat& start, const QTime& routeStart) {
    const int search = ++search_;
    const QString day = date.toString(Qt::ISODate);
    get(QStringLiteral("method=getEventList&all=1&datefrom=%1&dateto=%1").arg(day), [this, search, start, routeStart](const QByteArray& body) {
        if (search != search_) return;
        auto list = oris::parseEventList(body);
        if (!list) {
            emit searchFailed();
            return;
        }
        auto events = std::make_shared<std::vector<oris::Event>>(std::move(*list));
        getEvents(oris::missingParentIds(*events), [this, search, start, routeStart, events](const QHash<QString, oris::Event>& parents) {
            if (search != search_) return;
            for (oris::Event& e : *events)
                if (!e.position && parents.contains(e.parentId)) e.position = parents.value(e.parentId).position;
            oris::inheritParentPositions(*events);
            oris::rankEvents(*events, start);
            getEvents(oris::sameVenueIds(*events), [this, search, routeStart, events](const QHash<QString, oris::Event>& details) {
                if (search != search_) return;
                for (oris::Event& e : *events)
                    if (details.contains(e.id)) e.startTime = details.value(e.id).startTime;
                emit eventsFound(*events, oris::bestMatch(*events, routeStart));
            });
        });
    });
}

}  // namespace fr::ui
