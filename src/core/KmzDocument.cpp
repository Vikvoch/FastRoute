#include "core/KmzDocument.h"

#include "core/Document.h"
#include "core/DocumentSettings.h"
#include "core/Foundation.h"
#include "core/LongLatBox.h"
#include "core/SessionCollection.h"
#include "core/Transformation.h"
#include "io/DocumentIO.h"
#include "io/ImageLoader.h"
#include "io/KmzReader.h"

#include <QDir>
#include <QFile>
#include <QTemporaryFile>

namespace fr {

namespace {

// Port of QuickRouteJpegExtensionData.FromStream(...).Sessions.CalculateAverageTransformation() for an image held in
// memory: the QuickRoute JPEG reader works on files, so the image is written to a temporary file.
TransformationPtr quickRouteJpegTransformation(const QByteArray& imageBytes) {
    QTemporaryFile file;
    file.setFileTemplate(QDir::tempPath() + QStringLiteral("/FastRoute_kmz_XXXXXX.jpg"));
    if (!file.open()) return nullptr;
    file.write(imageBytes);
    file.close();
    const DocumentPtr document = io::openJpeg(file.fileName(), std::make_shared<DocumentSettings>());
    if (!document) return nullptr;
    return document->sessions()->calculateAverageTransformation();
}

}  // namespace

KmzDocument::KmzDocument(const QString& fileName) {
    QFile file(fileName);
    if (!file.open(QIODevice::ReadOnly)) throw Exception(file.errorString());
    calculateImageAndTransformationMatrix(file.readAll());
}

KmzDocument::KmzDocument(const QByteArray& kmzBytes) { calculateImageAndTransformationMatrix(kmzBytes); }

void KmzDocument::calculateImageAndTransformationMatrix(const QByteArray& kmzBytes) {
    transformation_ = std::make_shared<Transformation>();
    if (!io::kmzSupported()) throw Exception(QStringLiteral("KMZ files are not supported in this build (zip support missing)."));
    const std::optional<io::KmzGroundOverlay> overlay = io::readKmzGroundOverlay(kmzBytes);
    if (!overlay) return;  // no root-level .kml entry
    QSize imageSize;
    if (!overlay->imageBytes.isEmpty()) {
        imageStream_ = overlay->imageBytes;
        if (io::quickRouteJpegMapRect(imageStream_).has_value()) {
            if (TransformationPtr t = quickRouteJpegTransformation(imageStream_)) {
                transformation_ = t;
                return;
            }
        }
        imageSize = io::loadImage(imageStream_, overlay->imageFileName).image.size();
    }
    // FastRoute: the original throws a NullReferenceException when the overlay has no LatLonBox.
    if (!imageStream_.isEmpty() && overlay->hasLatLonBox) {
        LongLatBox box;
        box.setNorth(overlay->north);
        box.setSouth(overlay->south);
        box.setWest(overlay->west);
        box.setEast(overlay->east);
        box.setRotation(overlay->rotationRadians);
        transformation_ = std::make_shared<Transformation>(box, imageSize);
    }
}

}  // namespace fr
