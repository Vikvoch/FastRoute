#include "core/Map.h"

#include "core/Foundation.h"
#include "io/DocumentIO.h"
#include "io/ImageLoader.h"

#include <QEventLoop>
#include <QFile>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QTransform>
#include <QUrl>

#include <numbers>

namespace fr {

namespace detail {

QByteArray downloadUrl(const QString& url) {
    QNetworkAccessManager manager;
    QNetworkRequest request{QUrl(url)};
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply* reply = manager.get(request);
    QEventLoop loop;
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    if (!reply->isFinished()) loop.exec();
    if (reply->error() != QNetworkReply::NoError) {
        const QString message = reply->errorString();
        reply->deleteLater();
        throw Exception(message);
    }
    const QByteArray data = reply->readAll();
    reply->deleteLater();
    return data;
}

}  // namespace detail

namespace {

QByteArray readFile(const QString& fileName) {
    QFile file(fileName);
    if (!file.open(QIODevice::ReadOnly)) throw Exception(file.errorString());
    return file.readAll();
}

QImage toDrawableImage(const QImage& image) {
    if (image.format() == QImage::Format_ARGB32_Premultiplied) return image;
    return image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

}  // namespace

Map::Map(const QString& source, MapSourceType sourceType, MapStorageType storageType)
    : storageType_(storageType), sourceType_(sourceType), source_(source) {
    // GetImage(source, sourceType)
    QByteArray bytes;
    switch (sourceType) {
        case MapSourceType::FileSystem: bytes = readFile(source); break;
        case MapSourceType::Url: bytes = detail::downloadUrl(source); break;
    }
    image_ = stripQuickRouteHeader(bytes, source);
}

Map::Map(const QImage& image) : storageType_(MapStorageType::Inline), sourceType_(MapSourceType::FileSystem), image_(image) {}

Map::Map(const QByteArray& imageFileBytes) : storageType_(MapStorageType::Inline), sourceType_(MapSourceType::FileSystem) {
    image_ = stripQuickRouteHeader(imageFileBytes, QString());
}

MapPtr Map::fromSerializedData(const QString& source, MapSourceType sourceType, MapStorageType storageType, const QByteArray& rawData,
                               const QImage& image) {
    MapPtr map(new Map());
    map->source_ = source;
    map->sourceType_ = sourceType;
    map->storageType_ = storageType;
    switch (storageType) {
        case MapStorageType::Inline:
            map->rawData_ = rawData;
            if (!rawData.isEmpty())
                map->image_ = toDrawableImage(io::loadImage(rawData).image);
            else
                map->image_ = image;
            break;
        case MapStorageType::Reference:
            switch (sourceType) {
                case MapSourceType::FileSystem: map->image_ = toDrawableImage(io::loadImage(readFile(source), source).image); break;
                case MapSourceType::Url: map->image_ = toDrawableImage(io::loadImage(detail::downloadUrl(source), source).image); break;
            }
            break;
    }
    return map;
}

QImage Map::stripQuickRouteHeader(const QByteArray& bytes, const QString& fileNameHint) {
    if (bytes.isNull()) return QImage();
    const std::optional<QRect> mapRect = io::quickRouteJpegMapRect(bytes);
    io::LoadedImage loaded = io::loadImage(bytes, fileNameHint);
    // FastRoute: keep bytes that the original can read (re-encoded for formats System.Drawing cannot load).
    rawData_ = loaded.compatibleBytes.isEmpty() ? bytes : loaded.compatibleBytes;
    if (mapRect) {
        QImage result(mapRect->size(), QImage::Format_ARGB32_Premultiplied);
        result.fill(Qt::transparent);
        QPainter painter(&result);
        painter.drawImage(QRect(QPoint(0, 0), mapRect->size()), loaded.image, *mapRect);
        painter.end();
        return result;
    }
    return toDrawableImage(loaded.image);
}

void Map::rotateImage(double angle) {
    if (image_.isNull()) return;
    image_ = toDrawableImage(image_);
    const QImage original = image_.copy();
    QPainter painter(&image_);
    QTransform transform;
    const QPointF center(image_.width() / 2.0f, image_.height() / 2.0f);
    // QuickRoute quirk: Matrix.RotateAt takes degrees, but the original passes angle * PI / 180.
    transform.translate(center.x(), center.y());
    transform.rotate(static_cast<float>(angle * std::numbers::pi / 180.0));
    transform.translate(-center.x(), -center.y());
    painter.setTransform(transform);
    painter.drawImage(0, 0, original);
}

}  // namespace fr
