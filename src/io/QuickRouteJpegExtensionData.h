// FastRoute - port of QuickRoute.BusinessEntities.QuickRouteJpegExtensionData: the route data QuickRoute
// embeds in exported JPEG files (APP0 segments with the identifier "QuickRoute", see docs/qrt-format.md §4).
//
// Reading (Document.OpenFromJpeg, Map.StripQuickRouteHeader, KmzDocument, CreateNewForm):
//     auto data = QuickRouteJpegExtensionData::fromJpegBytes(bytes);   // nullptr when the JPEG has no QuickRoute data
//     data->mapLocationAndSizeInPixels(); data->sessions(); ...
//
// Writing - what ImageExporter.SetQuickRouteExtensionData does after rendering and encoding the image:
//     C#:  Image.Save(memoryStream, jpegEncoder, encoderParams);
//          QuickRouteJpegExtensionData.FromImageExporter(this).EmbedDataInImage(memoryStream, OutputStream);
//     C++: QByteArray jpeg = <encoded JPEG starting with SOI + JFIF APP0, e.g. QImageWriter "jpeg">;
//          jpeg = io::setQuickRouteExportExif(jpeg, document, quality);           // ImageExporter.SetExifData
//          auto data = QuickRouteJpegExtensionData::fromQuickRouteDocument(document, sessions, imageBounds, mapBounds,
//                                                                          percentualSize); // == FromImageExporter
//          QByteArray out = data->embedDataInImage(jpeg);
//   where (as in ImageExporter) imageBounds = QRect(0, 0, exportedImage.width(), exportedImage.height()),
//   mapBounds = the rectangle of the map inside the exported image (QRect(1, 66, mapW, mapH) for the framed
//   export) and percentualSize = ImageExporterProperties.PercentualSize (zoom).
//   embedQuickRouteExtension() bundles the last two steps.
#pragma once

#include "core/Foundation.h"
#include "core/Fwd.h"

#include <QByteArray>
#include <QRect>
#include <QString>

#include <memory>
#include <optional>
#include <vector>

namespace fr::io {

class QuickRouteJpegExtensionData;
using QuickRouteJpegExtensionDataPtr = std::shared_ptr<QuickRouteJpegExtensionData>;

class QuickRouteJpegExtensionData {
public:
    QuickRouteJpegExtensionData() = default;

    const QString& version() const { return version_; }
    void setVersion(const QString& v) { version_ = v; }
    const std::vector<LongLat>& mapCornerPositions() const { return mapCornerPositions_; }  // 4 corners or empty
    void setMapCornerPositions(const std::vector<LongLat>& v) { mapCornerPositions_ = v; }
    const std::vector<LongLat>& imageCornerPositions() const { return imageCornerPositions_; }
    void setImageCornerPositions(const std::vector<LongLat>& v) { imageCornerPositions_ = v; }
    const QRect& mapLocationAndSizeInPixels() const { return mapLocationAndSizeInPixels_; }  // Rectangle.Empty if absent
    void setMapLocationAndSizeInPixels(const QRect& v) { mapLocationAndSizeInPixels_ = v; }
    const SessionCollectionPtr& sessions() const { return sessions_; }
    void setSessions(const SessionCollectionPtr& v) { sessions_ = v; }
    double percentualSize() const { return percentualSize_; }
    void setPercentualSize(double v) { percentualSize_ = v; }

    static QuickRouteJpegExtensionDataPtr fromQuickRouteDocument(const Document& document);
    static QuickRouteJpegExtensionDataPtr fromQuickRouteDocument(const Document& document, const QRect& imageBounds, const QRect& mapBounds,
                                                                 double percentualSize);
    // Equivalent of FromImageExporter(exporter): (exporter.Document, exporter.Sessions, exporter.ImageBounds,
    // exporter.MapBounds, exporter.Properties.PercentualSize).
    static QuickRouteJpegExtensionDataPtr fromQuickRouteDocument(const Document& document, const SessionCollectionPtr& sessions,
                                                                 const QRect& imageBounds, const QRect& mapBounds, double percentualSize);

    // FromStream / FromJpegFile: nullptr when there is no QuickRoute data. Throws fr::Exception for corrupt data.
    static QuickRouteJpegExtensionDataPtr fromJpegBytes(const QByteArray& jpeg);
    static QuickRouteJpegExtensionDataPtr fromJpegFile(const QString& fileName);
    // ParseStream on the concatenated payload (without APP0 framing).
    static QuickRouteJpegExtensionDataPtr parse(const QByteArray& payload);

    // CreateQuickRouteJpegExtensionData: the payload. Requires image/map corners and sessions.
    QByteArray toBytes() const;
    // EmbedDataInImage: returns the source JPEG with this data embedded (empty if the source does not start
    // with SOI + APP0, like the original which then wrote nothing).
    QByteArray embedDataInImage(const QByteArray& sourceJpeg) const;

private:
    QString version_;
    std::vector<LongLat> mapCornerPositions_;
    std::vector<LongLat> imageCornerPositions_;
    QRect mapLocationAndSizeInPixels_;
    SessionCollectionPtr sessions_;
    double percentualSize_ = 1.0;
};

// ImageExporter.SetExifData: GPS position of the average map corner, JPEG quality (0x5010, only when
// `jpegQuality` is given, 0..1 like JpegEncodingInfo.Quality) and Software "QuickRoute <version>".
QByteArray setQuickRouteExportExif(const QByteArray& jpeg, const Document& document, std::optional<double> jpegQuality);

// fromQuickRouteDocument(document, sessions, imageBounds, mapBounds, percentualSize)->embedDataInImage(jpeg).
QByteArray embedQuickRouteExtension(const QByteArray& jpeg, const Document& document, const SessionCollectionPtr& sessions,
                                    const QRect& imageBounds, const QRect& mapBounds, double percentualSize);

// .NET DateTime.FromBinary / ToBinary (ToBinary is only used on UTC times by QuickRoute).
DateTime dateTimeFromNetBinary(int64_t data);
int64_t dateTimeToNetBinary(const DateTime& utc);

}  // namespace fr::io
