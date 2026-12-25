// FastRoute: requests to ORIS (https://oris.ceskyorientak.cz/API) for the "Add event" window.
//
// Only the date of the route and event ids are sent (not the registration number); the matching is done locally (core/OrisEvents.h).
// FR_ORIS_URL (environment) replaces the API URL, for testing with a local server.
#pragma once

#include "core/OrisEvents.h"

#include <QHash>
#include <QObject>

#include <functional>

class QNetworkAccessManager;

namespace fr::ui {

class OrisClient : public QObject {
    Q_OBJECT
public:
    explicit OrisClient(QObject* parent = nullptr);

    // Looks for the events of `date`, nearest to `start` first. Replaces a search in progress: only the last
    // search reports, with eventsFound() or searchFailed().
    void findEvents(const QDate& date, const LongLat& start, const QTime& routeStart);
    void cancelSearch() { search_++; }
    // Loads an event's details (map, classes); reports with eventLoaded() or loadFailed().
    void loadEvent(const QString& id);
    // Loads the runner's result; reports with resultLoaded() or loadFailed().
    void loadResult(const QString& eventId, const QString& registration, const QString& className);
    // Makes the next loadEvent() and loadResult() ask ORIS again.
    void forget(const QString& id);

signals:
    // `best` is the index of the event to select, -1 if none is near enough.
    void eventsFound(const std::vector<fr::oris::Event>& events, int best);
    void searchFailed();
    void eventLoaded(const fr::oris::Event& event);
    void loadFailed();
    // nullopt if the runner is not in the results or there are none yet.
    void resultLoaded(const QString& eventId, const std::optional<fr::oris::RunnerResult>& result);

private:
    void get(const QString& query, const std::function<void(const QByteArray&)>& done);  // empty data on failure
    void getEvent(const QString& id, const std::function<void(const std::optional<oris::Event>&)>& done);
    // Loads several events (failed ones are left out).
    void getEvents(const QStringList& ids, const std::function<void(const QHash<QString, oris::Event>&)>& done);

    QNetworkAccessManager* network_ = nullptr;
    QHash<QString, oris::Event> loaded_;
    QHash<QString, QByteArray> results_;  // replies by event id
    int search_ = 0;
};

}  // namespace fr::ui
