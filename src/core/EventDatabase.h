// FastRoute: the event database, a folder with one subfolder per event (no counterpart in QuickRoute).
//
//   <database>/2026_11_05 OST Brno - Slatina/       YYYY_MM_DD[-N] level place
//       Slatina NOPB.jpg                         map image, named "map name category"
//       Afternoon_Run.gpx                        route file with its original name
//       event.json                               EventInfo
//
// N numbers the events of a day that has more than one.
#pragma once

#include "core/Foundation.h"

#include <QDate>
#include <QDateTime>
#include <QJsonObject>
#include <QString>

#include <optional>

namespace fr::database {

struct EventInfo {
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

    QJsonObject toJson() const;
    static EventInfo fromJson(const QJsonObject& o);
};

inline constexpr const char* kEventFileName = "event.json";

// Whether the folder has an event.json.
bool isEventFolder(const QString& folder);
// Reads and changes the event.json of a folder; throw fr::Exception. Saving keeps everything in the file that
// EventInfo does not know or that has not changed; the folder and its files keep their names.
EventInfo readEvent(const QString& folder);
void saveEvent(const QString& folder, const EventInfo& info);
// Writes a new event.json, replacing an existing one; throws fr::Exception.
void writeEvent(const QString& folder, const EventInfo& info);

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
// Creates the event folder with copies of the map and the route and event.json. Never overwrites anything.
// Throws fr::Exception after undoing what was done.
CreatedEvent createEvent(const QString& databaseFolder, const EventInfo& info, const QString& mapSource, const QString& routeSource);

}  // namespace fr::database
