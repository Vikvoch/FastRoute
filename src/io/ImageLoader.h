// FastRoute - map image loading.
//
// Decodes every map image format QuickRoute accepted (GDI+ Image.FromStream: JPEG, PNG, GIF,
// BMP, TIFF; the "Image files" dialog filter listed jpg/jpeg/gif/png/tif/tiff) plus KMZ ground
// overlays, and the FastRoute additions HEIC/HEIF (libheif, fallback Windows Imaging Component),
// PDF (Qt Pdf, rendered on white) and WebP (Qt plugin).
//
// `compatibleBytes` is what must be stored in .qrt files (Map.rawData) so that the original
// QuickRoute (GDI+) can still open them: the original bytes for GDI+ formats, otherwise a
// re-encoded image - PNG for PDF / lossless / transparent content, JPEG quality 95 for photos
// (HEIC, lossy WebP).
#pragma once

#include <QByteArray>
#include <QImage>
#include <QString>
#include <QStringList>

namespace fr::io {

struct ImageLoadOptions {
    int pdfPage = 0;
    double pdfDpi = 300.0;
};

struct LoadedImage {
    QImage image;
    QByteArray compatibleBytes;
    QString format;  // "jpeg", "png", "gif", "bmp", "tiff", "heic", "pdf", "webp" (KMZ: format of the overlay image)
};

// Detects the format from the content (the file name hint is only used when the content is
// ambiguous) and decodes it. JPEG EXIF orientation is NOT applied (like QuickRoute); HEIC
// orientation (irot/imir) IS applied. Throws fr::Exception on failure.
LoadedImage loadImage(const QByteArray& bytes, const QString& fileNameHint = {}, const ImageLoadOptions& opts = {});

// Number of pages of a PDF document (0 if not a readable PDF).
int pdfPageCount(const QByteArray& bytes);

// Lower-case extensions without dot, e.g. {"jpg", "jpeg", "png", ...}. KMZ is listed only
// when includeKmz is true (QuickRoute offered it as a separate "Kmz files" filter).
QStringList supportedMapImageExtensions(bool includeKmz = false);

// Format id detected from the content ("jpeg", "png", "gif", "bmp", "tiff", "heic", "pdf",
// "webp", "kmz") or an empty string.
QString detectImageFormat(const QByteArray& bytes, const QString& fileNameHint = {});

// True for formats GDI+ (and thus the original QuickRoute) can decode.
bool isGdiPlusCompatibleFormat(const QString& format);

// Qt file dialog filter, e.g.
// "Image files (*.jpg *.jpeg ... *.pdf);;Kmz files (*.kmz);;All files (*.*)".
QString mapImageFileDialogFilter(bool includeKmz = true, bool includeAllFiles = true);
// Converts a .NET OpenFileDialog filter ("Desc (*.a; *.b)|*.a;*.b|Other|*.c") to Qt syntax.
QString netFilterToQtFilter(const QString& netFilter);

// HEIC support: "libheif", "wic" or "" (none).
QString heicBackend();

namespace detail {
// Internal entry points, exposed for tests.
QImage decodeHeicLibheif(const QByteArray& bytes, QString* error = nullptr);  // null if unavailable
// WIC decode; applyOrientation applies System.Photo.Orientation (used for HEIC only).
QImage decodeWithWic(const QByteArray& bytes, bool applyOrientation, QString* error = nullptr);  // null if unavailable
// Encodes a HEIC (libheif + x265). `exifOrientation` (1..8) is stored as irot/imir transform properties.
// Empty if unsupported, which is the case in the shipped build: vcpkg.json leaves out libheif's "hevc"
// (x265, GPL) feature.
QByteArray encodeHeic(const QImage& image, int quality = 80, int exifOrientation = 1);
}  // namespace detail

}  // namespace fr::io
