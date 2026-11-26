// FastRoute: transparent gzip support for imported activity files (e.g. "activity.gpx.gz" from Strava bulk
// exports). Not part of the original QuickRoute.
#pragma once

#include <QByteArray>
#include <QString>

namespace fr::importers {

class CompressedFile {
public:
    // True if the data starts with the gzip magic bytes (1F 8B).
    static bool isGzip(const QByteArray& data);
    // Returns the decompressed data if the data is gzip-compressed (all members of a multi-member stream are
    // concatenated), otherwise the data unchanged. Throws fr::Exception for corrupt gzip data or when FastRoute
    // was built without miniz.
    static QByteArray decompressIfGzip(const QByteArray& data);
    // "track.gpx.gz" -> "track.gpx", "track.GZ" -> "track"; other names are returned unchanged.
    static QString stripGzExtension(const QString& fileName);
    // Reads a file and decompresses it if it is gzip-compressed. Throws fr::Exception if the file can't be read.
    static QByteArray readFile(const QString& fileName);
};

}  // namespace fr::importers
