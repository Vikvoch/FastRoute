// FastRoute: the event database, a folder with one subfolder per event (no counterpart in QuickRoute).
//
//   <database>/2026_11_05 OST Brno - Slatina/       YYYY_MM_DD[-N] level place
//       Slatina NOPB.jpg                         map image, named "map name category"
//       Afternoon_Run.gpx                        route file with its original name
//       event.json                               EventInfo
//
// N numbers the events of a day that has more than one.
#pragma once

#include "core/EventDetails.h"
#include "core/Foundation.h"

#include <QDate>
#include <QDateTime>
#include <QJsonObject>
#include <QString>
#include <QStringList>

#include <optional>
#include <vector>

namespace fr::database {

// One map of an event with a map exchange. Each has its own document, whose route is cut to the part run on it.
struct EventMap {
    QString document;  // file names in the event's folder; the document may not be saved yet
    QString mapFile;   // empty if only the document is known

    bool operator==(const EventMap&) const = default;
};

struct EventInfo {
    QString uuid;       // identifies the event on the website; empty in files written before version 2
    QDate date;
    QDateTime startTime;
    std::optional<LongLat> startPosition;
    QString name;
    QString location;
    QString level;
    QString discipline;
    QString organiser;
    QString region;
    QString mapName;
    QString category;
    QString mapFile;    // file names; of an event added with createEvent, inside its folder
    QString routeFile;
    QString orisId;     // empty if the event is not from ORIS
    QString parentOrisId;  // of the multi-day event this is a stage of
    bool training = false;
    QString sport = QStringLiteral("OB");  // short name in ORIS
    bool night = false;
    Course course;
    Result result;
    std::optional<int> mapScale;  // 10000 for 1:10 000
    std::optional<double> contourInterval;  // metres
    QString resultsUrl;  // the splits page in ORIS or any other page with results
    std::vector<EventMap> maps;  // empty for an event with one map

    QJsonObject toJson() const;
    static EventInfo fromJson(const QJsonObject& o);
};

inline constexpr const char* kEventFileName = "event.json";

// Whether the folder has an event.json.
bool isEventFolder(const QString& folder);
// Reads and changes the event.json of a folder; throw fr::Exception. Saving keeps everything in the file that
// EventInfo does not know or that has not changed, and adds missing fields; the folder and its files keep their names.
EventInfo readEvent(const QString& folder);
void saveEvent(const QString& folder, const EventInfo& info);
// The event's uuid; adds one to the file if it has none. Throws fr::Exception.
QString ensureUuid(const QString& folder);
// Writes a new event.json, replacing an existing one; throws fr::Exception. An event without a uuid gets one.
void writeEvent(const QString& folder, const EventInfo& info);

inline constexpr int kMaxMaps = 10;  // as on the website

// The documents (.qrt) in the folder other than `document`, by name.
QStringList otherDocuments(const QString& folder, const QString& document);
// The document of the first map: from the list of maps, or named like the map file; empty if neither is there.
QString firstDocument(const QString& folder);
// Whether `document` is one of the event's maps, or the only one.
bool isEventDocument(const QString& folder, const QString& document);
// Adds a map image or a .qrt document after the others, copying it to the folder unless it is there. Never
// overwrites anything. The first call also lists `first`, the document of the first map. Throws fr::Exception.
EventMap addMap(const QString& folder, const QString& first, const QString& source);
// `index` is the position in EventInfo::maps, from 1. Keeps the files.
void removeMap(const QString& folder, int index);
// Replace the image of the map with this document, or the recorded route, with a copy of `source`. The old files stay
// in the folder: a map image whose name the new one needs becomes "name old". Throw fr::Exception.
void replaceMapFile(const QString& folder, const QString& document, const QString& source);
void replaceRouteFile(const QString& folder, const QString& source, const QDateTime& startTime, const std::optional<LongLat>& startPosition);

// Replaces characters that are not allowed in Windows file names and removes trailing dots and spaces.
QString sanitizeFileName(const QString& name);
// "map name category", without extension.
QString mapBaseName(const EventInfo& info);

// The folder an event will get. The first event of a day has no number; when a second one is added the first
// folder is renamed to "-1" (renameFrom / renameTo, empty if nothing is renamed). All are plain folder names.
struct FolderPlan {
    QString folderName;
    QString renameFrom;
    QString renameTo;
};
FolderPlan planFolder(const QString& databaseFolder, const EventInfo& info);

// Name of the folder of that day that already holds the ORIS event; empty if none.
QString findOrisEvent(const QString& databaseFolder, const QDate& date, const QString& orisId);

struct CreatedEvent {
    QString folder;        // absolute paths
    QString mapFile;
    QString routeFile;
    QString documentFile;  // where the .qrt belongs; not created
    QString renamedFrom;   // empty if no folder was renamed
    QString renamedTo;
};
// Creates the event folder with copies of the maps and the route and event.json. Never overwrites anything.
// `moreMaps` are the other maps of an event with a map exchange.
// Throws fr::Exception after undoing what was done.
CreatedEvent createEvent(const QString& databaseFolder, const EventInfo& info, const QString& mapSource, const QString& routeSource,
                         const QStringList& moreMaps = {});

}  // namespace fr::database
