// FastRoute: events of ORIS, the Czech orienteering information system (no counterpart in QuickRoute).
// Pure parsing and matching; the requests are made by fr::ui::OrisClient.
//
// API: https://oris.ceskyorientak.cz/API (JSON). Its types vary: "Data" is an object keyed "Event_<id>" but an
// empty array when there are no events, missing objects are empty arrays, and ids are strings, numbers or null.
#pragma once

#include "core/Foundation.h"

#include <QByteArray>
#include <QDate>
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
    bool cancelled = false;
    std::optional<LongLat> position;
    std::optional<double> distance;  // metres from the route's start; set by rankEvents()
    // Only in the reply for a single event (parseEvent):
    QString map;
    QTime startTime;
    QStringList classes;
};

// The event's page in ORIS; empty if the id is not a number.
QString eventUrl(const QString& id);

// Replies of getEventList and getEvent. nullopt if the reply is not valid or reports an error.
std::optional<std::vector<Event>> parseEventList(const QByteArray& json);
std::optional<Event> parseEvent(const QByteArray& json);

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
// Splits a file name "map name category", e.g. "Slatina NOPB" -> {"Slatina", "NOPB"}, if it ends with one of the
// event's classes or starts with the event's map name (shortMapName).
std::optional<std::pair<QString, QString>> splitMapFileName(const QString& baseName, const QStringList& classes, const QString& mapName);

}  // namespace fr::oris
