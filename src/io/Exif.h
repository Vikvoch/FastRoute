// FastRoute - minimal EXIF (TIFF-in-APP1) reader / writer.
//
// Covers what QuickRoute uses through ExifWorks / GDI+ property items:
//   IFD0  0x0131 Software (ASCII)             "QuickRoute 2.4"
//   IFD0  0x5010 JPEG quality (BYTE)           GDI+ PropertyTagJPEGQuality, read back by
//                                              Document.OpenFromJpeg (default 80 when absent)
//   GPS   0x0000 GPSVersionID (written by QR as LONG 0x00000202, a GDI+ quirk)
//   GPS   0x0001/0x0003 GPSLatitudeRef/GPSLongitudeRef ("N"/"S", "E"/"W")
//   GPS   0x0002/0x0004 GPSLatitude/GPSLongitude (3 RATIONALs: deg/1, min/1, sec*1e6/1e6)
// plus generic access to any tag in IFD0, the Exif sub-IFD, the GPS IFD, the Interoperability
// IFD and IFD1 (thumbnail). Pointer tags (0x8769, 0x8825, 0xA005, 0x0201/0x0202) are maintained
// automatically on serialisation. Byte order of the source is preserved (GDI+ writes "MM").
// Note: offsets inside opaque blobs (e.g. MakerNote) are not relocated.
#pragma once

#include <QByteArray>
#include <QString>

#include <cstdint>
#include <map>
#include <optional>
#include <utility>
#include <vector>

namespace fr::io {

enum class ExifType : uint16_t {
    Byte = 1,
    Ascii = 2,
    Short = 3,
    Long = 4,
    Rational = 5,
    SByte = 6,
    Undefined = 7,
    SShort = 8,
    SLong = 9,
    SRational = 10,
    Float = 11,
    Double = 12
};
int exifTypeSize(ExifType t);

enum class ExifIfd { Ifd0, Exif, Gps, Interop, Ifd1 };

namespace exiftag {
constexpr uint16_t ImageDescription = 0x010E;
constexpr uint16_t Make = 0x010F;
constexpr uint16_t Model = 0x0110;
constexpr uint16_t Orientation = 0x0112;
constexpr uint16_t Software = 0x0131;
constexpr uint16_t DateTime = 0x0132;
constexpr uint16_t JpegQuality = 0x5010;  // GDI+ PropertyTagJPEGQuality (20496)
constexpr uint16_t ExifIfdPointer = 0x8769;
constexpr uint16_t GpsIfdPointer = 0x8825;
constexpr uint16_t InteropIfdPointer = 0xA005;
constexpr uint16_t ThumbnailOffset = 0x0201;
constexpr uint16_t ThumbnailLength = 0x0202;
constexpr uint16_t GpsVersionId = 0x0000;
constexpr uint16_t GpsLatitudeRef = 0x0001;
constexpr uint16_t GpsLatitude = 0x0002;
constexpr uint16_t GpsLongitudeRef = 0x0003;
constexpr uint16_t GpsLongitude = 0x0004;
}  // namespace exiftag

struct ExifEntry {
    uint16_t tag = 0;
    ExifType type = ExifType::Undefined;
    uint32_t count = 0;
    QByteArray data;  // value bytes in the byte order of the owning ExifData (count * type size)
};

class ExifData {
public:
    ExifData() = default;
    explicit ExifData(bool bigEndian) : bigEndian_(bigEndian) {}

    // Parses a TIFF structure ("II*\0" / "MM\0*" ...). nullopt if malformed.
    static std::optional<ExifData> parseTiff(const QByteArray& tiff);
    // Parses the payload of an APP1 segment ("Exif\0\0" + TIFF).
    static std::optional<ExifData> parseApp1(const QByteArray& payload);
    // Finds the first APP1 "Exif" segment of a JPEG and parses it.
    static std::optional<ExifData> fromJpeg(const QByteArray& jpeg);

    QByteArray toTiff() const;
    QByteArray toApp1Payload() const;  // "Exif\0\0" + TIFF

    bool bigEndian() const { return bigEndian_; }
    bool isEmpty() const;

    const std::vector<ExifEntry>& entries(ExifIfd ifd) const;
    const ExifEntry* find(ExifIfd ifd, uint16_t tag) const;
    void set(ExifIfd ifd, const ExifEntry& e);  // replaces an existing tag
    bool remove(ExifIfd ifd, uint16_t tag);

    // Typed setters (values encoded in this ExifData's byte order).
    void setAscii(ExifIfd ifd, uint16_t tag, const QString& s);  // NUL-terminated
    void setBytes(ExifIfd ifd, uint16_t tag, const QByteArray& b, ExifType type = ExifType::Byte);
    void setShorts(ExifIfd ifd, uint16_t tag, const std::vector<uint16_t>& v);
    void setLongs(ExifIfd ifd, uint16_t tag, const std::vector<uint32_t>& v);
    void setRationals(ExifIfd ifd, uint16_t tag, const std::vector<std::pair<uint32_t, uint32_t>>& v);
    // Typed getters.
    std::optional<QString> ascii(ExifIfd ifd, uint16_t tag) const;
    std::optional<uint32_t> uintValue(ExifIfd ifd, uint16_t tag, int index = 0) const;  // BYTE/SHORT/LONG
    std::vector<std::pair<uint32_t, uint32_t>> rationals(ExifIfd ifd, uint16_t tag) const;

    // Thumbnail JPEG in IFD1 (JPEGInterchangeFormat); empty if none.
    const QByteArray& thumbnail() const { return thumbnail_; }
    void setThumbnail(const QByteArray& jpeg) { thumbnail_ = jpeg; }

    // ---- QuickRoute conveniences ----
    std::optional<QString> software() const { return ascii(ExifIfd::Ifd0, exiftag::Software); }
    void setSoftware(const QString& s) { setAscii(ExifIfd::Ifd0, exiftag::Software, s); }
    // 0x5010 quality in percent (QuickRoute: ExifWorks.GetProperty(20496, {80})[0]).
    std::optional<int> jpegQuality() const;
    void setJpegQuality(int percent);
    // GPS position in decimal degrees from GPSLatitude/Longitude + refs.
    std::optional<std::pair<double, double>> gpsLongLat() const;
    // Writes GPS tags exactly like ImageExporter.SetExifData (GPSVersionID as LONG 0x202,
    // refs and ExifUtil.GetExifGpsCoordinate rationals).
    void setGpsLongLat(double longitude, double latitude);

    // ExifUtil.GetExifGpsCoordinate: (deg, 1), (min, 1), (sec * 1e6, 1e6).
    // FastRoute: uses |coordinate| (the original cast negative values to uint).
    static std::vector<std::pair<uint32_t, uint32_t>> gpsCoordinateRationals(double coordinate);

private:
    uint16_t rd16(const char* p) const;
    uint32_t rd32(const char* p) const;
    void wr16(QByteArray& b, uint16_t v) const;
    void wr32(QByteArray& b, uint32_t v) const;

    bool bigEndian_ = true;
    std::map<ExifIfd, std::vector<ExifEntry>> ifds_;
    QByteArray thumbnail_;
};

// Replaces (or inserts) the APP1 "Exif" segment of a JPEG. A new segment is placed after the
// leading APP0 segments (JFIF + QuickRoute), which is where GDI+/QuickRoute put it.
// Returns the input unchanged if it is not a JPEG.
QByteArray setJpegExif(const QByteArray& jpeg, const ExifData& exif);

}  // namespace fr::io
