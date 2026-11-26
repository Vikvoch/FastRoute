// FastRoute - JPEG marker segment utilities.
//
// A JPEG file is SOI (FF D8) followed by marker segments (FF xx + 16-bit big-endian length
// including the length bytes + payload) up to and including SOS (FF DA); after the SOS header
// comes entropy-coded data (and, for progressive JPEGs, further DHT/SOS segments) up to EOI.
// JpegSegments splits the "header" part into segments and keeps everything after the first
// SOS header verbatim as `tail`, so join(split(x)) == x for any well-formed file.
//
// QuickRoute stores its route data in APP0 (FF E0) segments whose payload starts with the
// 10-byte identifier "QuickRoute" (see QuickRouteJpegExtensionData.cs and docs/qrt-format.md).
#pragma once

#include <QByteArray>

#include <cstdint>
#include <optional>
#include <vector>

namespace fr::io {

struct JpegSegment {
    uint8_t marker = 0;    // second marker byte, e.g. 0xE0 = APP0, 0xE1 = APP1, 0xDB = DQT, 0xDA = SOS
    QByteArray payload;    // segment content without marker and length bytes (empty for parameterless markers)
    qsizetype offset = -1; // file offset of the 0xFF byte (-1 for segments created in memory)

    bool isApp() const { return marker >= 0xE0 && marker <= 0xEF; }
    int appIndex() const { return isApp() ? marker - 0xE0 : -1; }
    bool hasLength() const;  // false for SOI/EOI/RSTn/TEM
    bool startsWith(const QByteArray& identifier) const { return payload.startsWith(identifier); }
};

class JpegSegments {
public:
    static constexpr int MaxPayloadSize = 65533;  // 65535 - 2 length bytes

    // Parses a JPEG; nullopt when the data does not start with SOI or a segment is truncated.
    static std::optional<JpegSegments> parse(const QByteArray& jpeg);
    static bool isJpeg(const QByteArray& data);

    // Re-assembles the file: SOI + segments + tail.
    QByteArray join() const;

    std::vector<JpegSegment>& segments() { return segments_; }
    const std::vector<JpegSegment>& segments() const { return segments_; }
    // Bytes following the first SOS segment (scan data ... EOI ... trailing bytes).
    const QByteArray& tail() const { return tail_; }
    void setTail(const QByteArray& t) { tail_ = t; }

    // Indexes of APPn segments whose payload starts with `identifier` (all when identifier is empty).
    std::vector<int> findApp(int n, const QByteArray& identifier = {}) const;
    // Concatenated payloads (identifier stripped) of the APPn segments starting with `identifier`,
    // in file order. Empty if none.
    QByteArray appData(int n, const QByteArray& identifier) const;
    // Removes all APPn segments starting with `identifier`; returns the number removed.
    int removeApp(int n, const QByteArray& identifier);
    // Inserts APPn segments carrying identifier + data at segment index `position`, splitting the
    // data into chunks so that each segment's payload is at most MaxPayloadSize bytes
    // (QuickRoute: 65523 data bytes + 10 identifier bytes per segment).
    void insertApp(int position, int n, const QByteArray& identifier, const QByteArray& data);
    // Index just after the leading run of APP0 segments (JFIF/JFXX), i.e. where QuickRoute
    // places its own data: SOI, APP0 "JFIF", APP0 "QuickRoute"..., then everything else.
    int positionAfterLeadingApp0() const;
    // Removes existing APPn+identifier segments and inserts the new data at `position`
    // (default: where the first removed segment was, else after the leading APP0 run).
    void replaceApp(int n, const QByteArray& identifier, const QByteArray& data, int position = -1);

private:
    std::vector<JpegSegment> segments_;
    QByteArray tail_;
};

// QuickRoute's APP0 identifier: ASCII "QuickRoute" (no terminator).
QByteArray quickRouteJpegIdentifier();

// Exactly QuickRouteJpegExtensionData.FromStream: walks the markers from SOI, collecting the payload
// of APP0 "QuickRoute" segments until the first other segment after data was found. Like the
// original, it stops at the first non-APP0 marker (so the QuickRoute segments must follow SOI/APP0
// directly). Returns the raw extension payload (tag/length records), empty if none.
QByteArray extractQuickRouteJpegData(const QByteArray& jpeg);

// Exactly QuickRouteJpegExtensionData.EmbedDataInImage: requires the source to start with SOI + APP0
// (returns an empty array otherwise), writes SOI + first APP0, the new QuickRoute APP0 segments
// (65523 data bytes each), then copies the remaining APP0 segments except old QuickRoute ones and
// everything from the first non-APP0 marker on verbatim.
QByteArray embedQuickRouteJpegData(const QByteArray& jpeg, const QByteArray& extensionData);

// Document.GetFileFormat's JPEG test: FF D8 FF E0 at 0 and "JFIF\0" at offset 6.
bool hasJfifHeader(const QByteArray& data);

}  // namespace fr::io
