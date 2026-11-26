// FastRoute - KMZ ground overlay extraction (QuickRoute KmzDocument, file part only).
//
// KmzDocument.CalculateImageAndTransformationMatrix: the first root-level *.kml entry is parsed,
// its first GroundOverlay gives Icon/href (the image entry name inside the archive) and the
// LatLonBox (north, south, east, west, rotation in degrees -> radians). The image entry is
// returned verbatim; building the Transformation (or reading a QuickRoute JPEG extension from the
// image) is up to the caller.
#pragma once

#include <QByteArray>
#include <QString>

#include <optional>

namespace fr::io {

struct KmzGroundOverlay {
    QString kmlFileName;
    QString imageFileName;  // Icon/href
    QByteArray imageBytes;  // empty if the referenced entry was not found
    bool hasLatLonBox = false;
    double north = 0.0, south = 0.0, east = 0.0, west = 0.0;
    double rotationRadians = 0.0;  // LatLonBox/rotation / 180 * PI
};

// True if FastRoute was built with zip support (miniz).
bool kmzSupported();

// Returns nullopt when the archive contains no root-level .kml file. Throws fr::Exception for
// unreadable archives / KML.
std::optional<KmzGroundOverlay> readKmzGroundOverlay(const QByteArray& kmzBytes);

}  // namespace fr::io
