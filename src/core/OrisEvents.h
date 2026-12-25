// FastRoute: events of ORIS, the Czech orienteering information system (no counterpart in QuickRoute).
// Pure parsing and matching; the requests are made by fr::ui::OrisClient.
//
// API: https://oris.ceskyorientak.cz/API (JSON). Its types vary: "Data" is an object keyed "Event_<id>" but an
// empty array when there are no events, missing objects are empty arrays, and ids are strings, numbers or null.
#pragma once

#include "core/EventDetails.h"
#include "core/Foundation.h"

#include <QByteArray>
#include <QDate>
#include <QHash>
#include <QString>
#include <QStringList>
#include <QTime>

#include <optional>
#include <utility>
#include <vector>

namespace fr::oris {

struct Event {
    QString id;
    QString parentId;  // empty unless this is a stage of a multi-stage event
    QString name;
    QDate date;
    QString place;
    QString level;       // short name, e.g. "OŽ"
    QString discipline;  // short name, e.g. "MD"
    QString organiser;   // names of the one or two organising clubs
    QString region;      // names of the regions, e.g. "Východočeská"
    QString sport;       // "OB", "MTBO", "LOB"...
    bool cancelled = false;
    std::optional<LongLat> position;
    std::optional<double> distance;  // metres from the route's start; set by rankEvents()
    // Only in the reply for a single event (parseEvent):
    QString map;
    QTime startTime;
    QStringList classes;
    QHash<QString, QString> classIds;  // by class
    QHash<QString, database::Course> courses;  // by class; only those with any detail
};

// Short and full names of ORIS's disciplines and levels, e.g. {"MD", "Střední trať"}. Data of ORIS, not translated.
const std::vector<std::pair<QString, QString>>& disciplines();
const std::vector<std::pair<QString, QString>>& levels();
// Whether the level or discipline is that of a training or camp and not of a race.
bool isTraining(const QString& level, const QString& discipline);
bool isNight(const QString& discipline);

// The event's page in ORIS; empty if the id is not a number.
QString eventUrl(const QString& id);
// The page with the split times of a class; empty if an id is not a number.
QString splitsUrl(const QString& eventId, const QString& classId);
// Whether the link is one made by splitsUrl(), for any event and class.
bool isSplitsUrl(const QString& url);

// Replies of getEventList and getEvent. nullopt if the reply is not valid or reports an error.
std::optional<std::vector<Event>> parseEventList(const QByteArray& json);
std::optional<Event> parseEvent(const QByteArray& json);

// A runner's line in the reply of getEventResults.
struct RunnerResult {
    QString className;
    database::Result result;
};
// Finds the runner by registration number ("ABC0001"), in the class `className` if the runner has more results.
// nullopt if there are no results or the runner is not in them.
std::optional<RunnerResult> parseResult(const QByteArray& json, const QString& registration, const QString& className);

// Stages usually have no position of their own: copies it from the parent event if that is in the list.
void inheritParentPositions(std::vector<Event>& events);
// Parents to load because a stage still has no position.
QStringList missingParentIds(const std::vector<Event>& events);

// Removes cancelled events and the parents of listed stages, and sorts by distance to `start`
// (events without a position last).
void rankEvents(std::vector<Event>& events, const LongLat& start);

// The nearest event is selected automatically only within this distance.
inline constexpr double kMaxMatchDistance = 10000.0;

// Ids of the events (at most 5) at practically the same place as the nearest one, e.g. two races in one day.
// Empty if the nearest event has no such competitor. Expects ranked events.
QStringList sameVenueIds(const std::vector<Event>& ranked);
// Index of the best match or -1. Between events at the same venue the one that started last before the
// route did (with a small margin) wins; without start times the nearest.
int bestMatch(const std::vector<Event>& ranked, const QTime& routeStart);

// The "Map" field is often a long description ("Špičák 26, 1:10000, E 5m, ..."): the part before the first comma.
QString shortMapName(const QString& map);
// The scale (10000) and the contour interval (5) in that description, if it has them.
std::optional<int> mapScale(const QString& map);
std::optional<double> contourInterval(const QString& map);
// Splits a file name "map name category", e.g. "Slatina NOPB" -> {"Slatina", "NOPB"}, if it ends with one of the
// event's classes or starts with the event's map name (shortMapName).
std::optional<std::pair<QString, QString>> splitMapFileName(const QString& baseName, const QStringList& classes, const QString& mapName);

}  // namespace fr::oris
