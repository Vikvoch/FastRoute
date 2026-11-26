// Port of QuickRoute.BusinessEntities.Map (the map image and where it came from).
#pragma once

#include "core/Fwd.h"
#include "core/MapSourceType.h"
#include "core/MapStorageType.h"

#include <QByteArray>
#include <QImage>
#include <QString>

namespace fr {

class Map {
public:
    // Loads the image from a file or URL. QuickRoute JPEG files are cropped to the embedded map area.
    Map(const QString& source, MapSourceType sourceType, MapStorageType storageType);
    explicit Map(const QImage& image);
    // C# Map(Stream): image file bytes (QuickRoute JPEG files are cropped to the embedded map area).
    explicit Map(const QByteArray& imageFileBytes);

    // Port of the C# deserialization constructor: inline maps are decoded from rawData (or use 'image' when rawData
    // is empty); reference maps are loaded from the source file/URL.
    static MapPtr fromSerializedData(const QString& source, MapSourceType sourceType, MapStorageType storageType, const QByteArray& rawData,
                                     const QImage& image = QImage());

    MapStorageType storageType() const { return storageType_; }
    void setStorageType(MapStorageType v) { storageType_ = v; }
    MapSourceType sourceType() const { return sourceType_; }
    const QImage& image() const { return image_; }
    const QString& source() const { return source_; }  // null QString for in-memory maps
    // The original image file bytes (stored in .qrt files when the storage type is Inline); empty = C# null.
    const QByteArray& rawData() const { return rawData_; }

    // Port of the original (including its quirk of passing radians to a degree-based rotation).
    void rotateImage(double angle);

private:
    Map() = default;
    QImage stripQuickRouteHeader(const QByteArray& bytes, const QString& fileNameHint);

    MapStorageType storageType_ = MapStorageType::Inline;
    MapSourceType sourceType_ = MapSourceType::FileSystem;
    QImage image_;
    QString source_;
    QByteArray rawData_;  // non-serialized in the original; written by the custom serializer
};

namespace detail {
// Downloads a URL synchronously (QNetworkAccessManager + local event loop). Throws fr::Exception on failure.
QByteArray downloadUrl(const QString& url);
}  // namespace detail

}  // namespace fr
