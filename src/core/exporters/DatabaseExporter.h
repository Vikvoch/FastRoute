// FastRoute: what the event database website gets for an event: the map in three sizes, the GPX, the route in map
// pixels, and the position of the map. The upload contract is docs/api.md of the website.
#pragma once

#include "core/EventDatabase.h"
#include "core/Fwd.h"

#include <QByteArray>
#include <QImage>
#include <QJsonObject>
#include <QString>

#include <optional>
#include <vector>

namespace fr::exporters {

class DatabaseExporter {
public:
    struct File {
        QString kind;  // "map", "display", "thumb", "gpx" or "route"
        QString contentType;
        QString name;
        QByteArray data;
        int map = 0;  // 0 is the first map
    };
    // A map of the event with its document's route.
    struct MapSource {
        SessionPtr session;
        MapPtr map;
        QString mapFile;
        // The part of the route run on this map; set by arrange().
        std::optional<DateTime> from;
        std::optional<DateTime> to;
    };
    struct Upload {
        QJsonObject manifest;  // the body of the first request, complete
        std::vector<File> files;
    };

    // Copies what is needed from the session and the map. Throws fr::Exception if the event cannot be uploaded.
    DatabaseExporter(const SessionPtr& session, const MapPtr& map, const database::EventInfo& event);
    // Several maps, in any order. Statistics and GPX are of all their parts together.
    DatabaseExporter(const std::vector<MapSource>& maps, const database::EventInfo& event);

    // Puts the maps in the order they were run and finds the exchanges from where the routes were cut. It is enough
    // if one of two consecutive maps is cut. Throws fr::Exception if neither is.
    static std::vector<MapSource> arrange(std::vector<MapSource> maps);
    // Whether a part of the run between two arranged maps is on neither.
    static bool hasGap(const std::vector<MapSource>& arranged);

    // Encodes the images, which takes seconds. Uses no shared data: may run on another thread.
    Upload create() const;

private:
    struct MapData {
        QImage image;
        QByteArray originalBytes;
        QByteArray route;
        QString name;
    };
    QJsonObject manifest_;  // without files
    std::vector<MapData> maps_;
    QByteArray gpx_;
    QString routeName_;
};

}  // namespace fr::exporters
