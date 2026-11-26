#include "io/Exif.h"

#include "io/JpegSegments.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <set>

namespace fr::io {

int exifTypeSize(ExifType t) {
    switch (t) {
    case ExifType::Byte:
    case ExifType::Ascii:
    case ExifType::SByte:
    case ExifType::Undefined: return 1;
    case ExifType::Short:
    case ExifType::SShort: return 2;
    case ExifType::Long:
    case ExifType::SLong:
    case ExifType::Float: return 4;
    case ExifType::Rational:
    case ExifType::SRational:
    case ExifType::Double: return 8;
    }
    return 1;
}

uint16_t ExifData::rd16(const char* p) const {
    const auto* u = reinterpret_cast<const uint8_t*>(p);
    return bigEndian_ ? static_cast<uint16_t>((u[0] << 8) | u[1]) : static_cast<uint16_t>((u[1] << 8) | u[0]);
}

uint32_t ExifData::rd32(const char* p) const {
    const auto* u = reinterpret_cast<const uint8_t*>(p);
    return bigEndian_ ? (uint32_t(u[0]) << 24) | (uint32_t(u[1]) << 16) | (uint32_t(u[2]) << 8) | u[3]
                      : (uint32_t(u[3]) << 24) | (uint32_t(u[2]) << 16) | (uint32_t(u[1]) << 8) | u[0];
}

void ExifData::wr16(QByteArray& b, uint16_t v) const {
    if (bigEndian_) b.append(static_cast<char>(v >> 8)).append(static_cast<char>(v & 0xFF));
    else b.append(static_cast<char>(v & 0xFF)).append(static_cast<char>(v >> 8));
}

void ExifData::wr32(QByteArray& b, uint32_t v) const {
    if (bigEndian_) {
        for (int s = 24; s >= 0; s -= 8) b.append(static_cast<char>((v >> s) & 0xFF));
    } else {
        for (int s = 0; s <= 24; s += 8) b.append(static_cast<char>((v >> s) & 0xFF));
    }
}

std::optional<ExifData> ExifData::parseTiff(const QByteArray& t) {
    if (t.size() < 8) return std::nullopt;
    ExifData e;
    if (t.startsWith("MM")) e.bigEndian_ = true;
    else if (t.startsWith("II")) e.bigEndian_ = false;
    else return std::nullopt;
    if (e.rd16(t.constData() + 2) != 42) return std::nullopt;
    const qsizetype n = t.size();
    std::set<uint32_t> visited;

    // Reads one IFD; returns the next-IFD offset (0 if none). Pointer tags are followed.
    std::function<uint32_t(uint32_t, ExifIfd)> readIfd = [&](uint32_t off, ExifIfd which) -> uint32_t {
        if (off < 8 || off + 2 > static_cast<uint64_t>(n) || !visited.insert(off).second) return 0;
        const int count = e.rd16(t.constData() + off);
        if (off + 2 + 12ull * count + 4 > static_cast<uint64_t>(n)) return 0;
        uint32_t thumbOff = 0, thumbLen = 0;
        for (int i = 0; i < count; ++i) {
            const char* p = t.constData() + off + 2 + 12 * i;
            ExifEntry entry;
            entry.tag = e.rd16(p);
            const uint16_t type = e.rd16(p + 2);
            if (type < 1 || type > 12) continue;
            entry.type = static_cast<ExifType>(type);
            entry.count = e.rd32(p + 4);
            const uint64_t size = static_cast<uint64_t>(entry.count) * exifTypeSize(entry.type);
            if (size <= 4) {
                entry.data = QByteArray(p + 8, static_cast<qsizetype>(size));
            } else {
                const uint32_t vo = e.rd32(p + 8);
                if (vo + size > static_cast<uint64_t>(n)) continue;
                entry.data = t.mid(vo, static_cast<qsizetype>(size));
            }
            const uint32_t pointer = size == 4 ? e.rd32(entry.data.constData()) : 0;
            if (which == ExifIfd::Ifd0 && entry.tag == exiftag::ExifIfdPointer) {
                readIfd(pointer, ExifIfd::Exif);
                continue;
            }
            if (which == ExifIfd::Ifd0 && entry.tag == exiftag::GpsIfdPointer) {
                readIfd(pointer, ExifIfd::Gps);
                continue;
            }
            if (which == ExifIfd::Exif && entry.tag == exiftag::InteropIfdPointer) {
                readIfd(pointer, ExifIfd::Interop);
                continue;
            }
            if (which == ExifIfd::Ifd1 && entry.tag == exiftag::ThumbnailOffset) {
                thumbOff = pointer;
                continue;
            }
            if (which == ExifIfd::Ifd1 && entry.tag == exiftag::ThumbnailLength) {
                thumbLen = entry.type == ExifType::Short ? e.rd16(entry.data.constData()) : pointer;
                continue;
            }
            e.ifds_[which].push_back(std::move(entry));
        }
        if (thumbOff && thumbLen && thumbOff + static_cast<uint64_t>(thumbLen) <= static_cast<uint64_t>(n))
            e.thumbnail_ = t.mid(thumbOff, thumbLen);
        return e.rd32(t.constData() + off + 2 + 12 * count);
    };

    const uint32_t next = readIfd(e.rd32(t.constData() + 4), ExifIfd::Ifd0);
    if (next) readIfd(next, ExifIfd::Ifd1);
    return e;
}

std::optional<ExifData> ExifData::parseApp1(const QByteArray& payload) {
    if (!payload.startsWith(QByteArray("Exif\0\0", 6))) return std::nullopt;
    return parseTiff(payload.mid(6));
}

std::optional<ExifData> ExifData::fromJpeg(const QByteArray& jpeg) {
    auto segs = JpegSegments::parse(jpeg);
    if (!segs) return std::nullopt;
    for (int i : segs->findApp(1, QByteArray("Exif\0\0", 6))) {
        if (auto e = parseApp1(segs->segments()[static_cast<size_t>(i)].payload)) return e;
    }
    return std::nullopt;
}

bool ExifData::isEmpty() const {
    for (const auto& [k, v] : ifds_)
        if (!v.empty()) return false;
    return thumbnail_.isEmpty();
}

const std::vector<ExifEntry>& ExifData::entries(ExifIfd ifd) const {
    static const std::vector<ExifEntry> none;
    auto it = ifds_.find(ifd);
    return it == ifds_.end() ? none : it->second;
}

const ExifEntry* ExifData::find(ExifIfd ifd, uint16_t tag) const {
    for (const auto& e : entries(ifd))
        if (e.tag == tag) return &e;
    return nullptr;
}

void ExifData::set(ExifIfd ifd, const ExifEntry& entry) {
    auto& v = ifds_[ifd];
    for (auto& e : v) {
        if (e.tag == entry.tag) {
            e = entry;
            return;
        }
    }
    v.push_back(entry);
}

bool ExifData::remove(ExifIfd ifd, uint16_t tag) {
    auto& v = ifds_[ifd];
    const auto before = v.size();
    v.erase(std::remove_if(v.begin(), v.end(), [&](const ExifEntry& e) { return e.tag == tag; }), v.end());
    return v.size() != before;
}

void ExifData::setAscii(ExifIfd ifd, uint16_t tag, const QString& s) {
    QByteArray b = s.toUtf8();
    b.append('\0');
    set(ifd, ExifEntry{tag, ExifType::Ascii, static_cast<uint32_t>(b.size()), b});
}

void ExifData::setBytes(ExifIfd ifd, uint16_t tag, const QByteArray& b, ExifType type) {
    set(ifd, ExifEntry{tag, type, static_cast<uint32_t>(b.size() / exifTypeSize(type)), b});
}

void ExifData::setShorts(ExifIfd ifd, uint16_t tag, const std::vector<uint16_t>& v) {
    QByteArray b;
    for (uint16_t x : v) wr16(b, x);
    set(ifd, ExifEntry{tag, ExifType::Short, static_cast<uint32_t>(v.size()), b});
}

void ExifData::setLongs(ExifIfd ifd, uint16_t tag, const std::vector<uint32_t>& v) {
    QByteArray b;
    for (uint32_t x : v) wr32(b, x);
    set(ifd, ExifEntry{tag, ExifType::Long, static_cast<uint32_t>(v.size()), b});
}

void ExifData::setRationals(ExifIfd ifd, uint16_t tag, const std::vector<std::pair<uint32_t, uint32_t>>& v) {
    QByteArray b;
    for (const auto& [num, den] : v) {
        wr32(b, num);
        wr32(b, den);
    }
    set(ifd, ExifEntry{tag, ExifType::Rational, static_cast<uint32_t>(v.size()), b});
}

std::optional<QString> ExifData::ascii(ExifIfd ifd, uint16_t tag) const {
    const ExifEntry* e = find(ifd, tag);
    if (!e) return std::nullopt;
    QByteArray b = e->data;
    const qsizetype z = b.indexOf('\0');
    if (z >= 0) b.truncate(z);
    return QString::fromUtf8(b);
}

std::optional<uint32_t> ExifData::uintValue(ExifIfd ifd, uint16_t tag, int index) const {
    const ExifEntry* e = find(ifd, tag);
    if (!e || index < 0 || static_cast<uint32_t>(index) >= e->count) return std::nullopt;
    const int sz = exifTypeSize(e->type);
    const char* p = e->data.constData() + index * sz;
    if (e->data.size() < (index + 1) * sz) return std::nullopt;
    switch (e->type) {
    case ExifType::Byte:
    case ExifType::Undefined:
    case ExifType::SByte:
    case ExifType::Ascii: return static_cast<uint8_t>(*p);
    case ExifType::Short:
    case ExifType::SShort: return rd16(p);
    case ExifType::Long:
    case ExifType::SLong: return rd32(p);
    default: return std::nullopt;
    }
}

std::vector<std::pair<uint32_t, uint32_t>> ExifData::rationals(ExifIfd ifd, uint16_t tag) const {
    std::vector<std::pair<uint32_t, uint32_t>> r;
    const ExifEntry* e = find(ifd, tag);
    if (!e || (e->type != ExifType::Rational && e->type != ExifType::SRational)) return r;
    for (uint32_t i = 0; i < e->count && (i + 1) * 8 <= static_cast<uint32_t>(e->data.size()); ++i)
        r.emplace_back(rd32(e->data.constData() + i * 8), rd32(e->data.constData() + i * 8 + 4));
    return r;
}

std::optional<int> ExifData::jpegQuality() const {
    const auto v = uintValue(ExifIfd::Ifd0, exiftag::JpegQuality);
    if (!v) return std::nullopt;
    return static_cast<int>(*v);
}

void ExifData::setJpegQuality(int percent) {
    setBytes(ExifIfd::Ifd0, exiftag::JpegQuality, QByteArray(1, static_cast<char>(static_cast<uint8_t>(percent))), ExifType::Byte);
}

std::optional<std::pair<double, double>> ExifData::gpsLongLat() const {
    const auto lat = rationals(ExifIfd::Gps, exiftag::GpsLatitude);
    const auto lon = rationals(ExifIfd::Gps, exiftag::GpsLongitude);
    if (lat.size() < 3 || lon.size() < 3) return std::nullopt;
    auto toDeg = [](const std::vector<std::pair<uint32_t, uint32_t>>& r) {
        double d = 0.0, f = 1.0;
        for (int i = 0; i < 3; ++i) {
            if (r[static_cast<size_t>(i)].second) d += f * r[static_cast<size_t>(i)].first / r[static_cast<size_t>(i)].second;
            f /= 60.0;
        }
        return d;
    };
    double la = toDeg(lat), lo = toDeg(lon);
    if (ascii(ExifIfd::Gps, exiftag::GpsLatitudeRef).value_or(QStringLiteral("N")).startsWith(QLatin1Char('S'))) la = -la;
    if (ascii(ExifIfd::Gps, exiftag::GpsLongitudeRef).value_or(QStringLiteral("E")).startsWith(QLatin1Char('W'))) lo = -lo;
    return std::make_pair(lo, la);
}

std::vector<std::pair<uint32_t, uint32_t>> ExifData::gpsCoordinateRationals(double coordinate) {
    coordinate = std::abs(coordinate);
    const auto deg = static_cast<uint32_t>(coordinate);
    const auto min = static_cast<uint32_t>(60.0 * coordinate - static_cast<double>(60 * deg));
    const auto sec = static_cast<uint32_t>(1000000.0 * (3600.0 * coordinate - static_cast<double>(3600 * deg + 60 * min)));
    return {{deg, 1u}, {min, 1u}, {sec, 1000000u}};
}

void ExifData::setGpsLongLat(double longitude, double latitude) {
    // ImageExporter.SetExifData: SetProperty(0, {2,2,0,0}, UnsignedLong) -> LONG 0x00000202.
    setLongs(ExifIfd::Gps, exiftag::GpsVersionId, {0x00000202u});
    setAscii(ExifIfd::Gps, exiftag::GpsLongitudeRef, longitude < 0.0 ? QStringLiteral("W") : QStringLiteral("E"));
    setRationals(ExifIfd::Gps, exiftag::GpsLongitude, gpsCoordinateRationals(longitude));
    setAscii(ExifIfd::Gps, exiftag::GpsLatitudeRef, latitude < 0.0 ? QStringLiteral("S") : QStringLiteral("N"));
    setRationals(ExifIfd::Gps, exiftag::GpsLatitude, gpsCoordinateRationals(latitude));
}

QByteArray ExifData::toTiff() const {
    struct Block {
        ExifIfd ifd;
        std::vector<ExifEntry> entries;
        uint32_t offset = 0;
        uint32_t size = 0;
    };
    auto sorted = [&](ExifIfd ifd) {
        std::vector<ExifEntry> v = entries(ifd);
        return v;
    };
    std::vector<ExifEntry> ifd0 = sorted(ExifIfd::Ifd0), exif = sorted(ExifIfd::Exif), gps = sorted(ExifIfd::Gps),
                           interop = sorted(ExifIfd::Interop), ifd1 = sorted(ExifIfd::Ifd1);
    const bool hasInterop = !interop.empty();
    const bool hasExif = !exif.empty() || hasInterop;
    const bool hasGps = !gps.empty();
    const bool hasIfd1 = !ifd1.empty() || !thumbnail_.isEmpty();
    // Placeholders for pointer tags (values patched below).
    auto placeholder = [](uint16_t tag) { return ExifEntry{tag, ExifType::Long, 1, QByteArray(4, '\0')}; };
    if (hasExif) ifd0.push_back(placeholder(exiftag::ExifIfdPointer));
    if (hasGps) ifd0.push_back(placeholder(exiftag::GpsIfdPointer));
    if (hasInterop) exif.push_back(placeholder(exiftag::InteropIfdPointer));
    if (!thumbnail_.isEmpty()) {
        ifd1.push_back(placeholder(exiftag::ThumbnailOffset));
        ifd1.push_back(placeholder(exiftag::ThumbnailLength));
    }
    std::vector<Block> blocks;
    blocks.push_back({ExifIfd::Ifd0, ifd0});
    if (hasExif) blocks.push_back({ExifIfd::Exif, exif});
    if (hasInterop) blocks.push_back({ExifIfd::Interop, interop});
    if (hasGps) blocks.push_back({ExifIfd::Gps, gps});
    if (hasIfd1) blocks.push_back({ExifIfd::Ifd1, ifd1});
    uint32_t pos = 8;
    for (auto& b : blocks) {
        std::sort(b.entries.begin(), b.entries.end(), [](const ExifEntry& x, const ExifEntry& y) { return x.tag < y.tag; });
        b.offset = pos;
        uint32_t size = 2 + 12 * static_cast<uint32_t>(b.entries.size()) + 4;
        for (const auto& e : b.entries)
            if (e.data.size() > 4) size += static_cast<uint32_t>((e.data.size() + 1) & ~qsizetype(1));
        b.size = size;
        pos += size;
    }
    const uint32_t thumbOffset = pos;
    auto blockOffset = [&](ExifIfd ifd) -> uint32_t {
        for (const auto& b : blocks)
            if (b.ifd == ifd) return b.offset;
        return 0;
    };
    auto patch = [&](ExifEntry& e, uint32_t v) {
        QByteArray d;
        wr32(d, v);
        e.data = d;
    };

    QByteArray out;
    out.append(bigEndian_ ? "MM" : "II");
    wr16(out, 42);
    wr32(out, 8);
    for (size_t bi = 0; bi < blocks.size(); ++bi) {
        Block& b = blocks[bi];
        for (auto& e : b.entries) {
            if (b.ifd == ExifIfd::Ifd0 && e.tag == exiftag::ExifIfdPointer) patch(e, blockOffset(ExifIfd::Exif));
            if (b.ifd == ExifIfd::Ifd0 && e.tag == exiftag::GpsIfdPointer) patch(e, blockOffset(ExifIfd::Gps));
            if (b.ifd == ExifIfd::Exif && e.tag == exiftag::InteropIfdPointer) patch(e, blockOffset(ExifIfd::Interop));
            if (b.ifd == ExifIfd::Ifd1 && e.tag == exiftag::ThumbnailOffset) patch(e, thumbOffset);
            if (b.ifd == ExifIfd::Ifd1 && e.tag == exiftag::ThumbnailLength) patch(e, static_cast<uint32_t>(thumbnail_.size()));
        }
        wr16(out, static_cast<uint16_t>(b.entries.size()));
        uint32_t dataPos = b.offset + 2 + 12 * static_cast<uint32_t>(b.entries.size()) + 4;
        QByteArray dataArea;
        for (const auto& e : b.entries) {
            wr16(out, e.tag);
            wr16(out, static_cast<uint16_t>(e.type));
            wr32(out, e.count);
            if (e.data.size() <= 4) {
                out.append(e.data);
                out.append(QByteArray(4 - e.data.size(), '\0'));
            } else {
                wr32(out, dataPos + static_cast<uint32_t>(dataArea.size()));
                dataArea.append(e.data);
                if (dataArea.size() & 1) dataArea.append('\0');
            }
        }
        const bool linkIfd1 = b.ifd == ExifIfd::Ifd0 && hasIfd1;
        wr32(out, linkIfd1 ? blockOffset(ExifIfd::Ifd1) : 0);
        out.append(dataArea);
    }
    out.append(thumbnail_);
    return out;
}

QByteArray ExifData::toApp1Payload() const { return QByteArray("Exif\0\0", 6) + toTiff(); }

QByteArray setJpegExif(const QByteArray& jpeg, const ExifData& exif) {
    auto segs = JpegSegments::parse(jpeg);
    if (!segs) return jpeg;
    const QByteArray id("Exif\0\0", 6);
    const QByteArray tiff = exif.toTiff();
    const auto existing = segs->findApp(1, id);
    int position = existing.empty() ? segs->positionAfterLeadingApp0() : existing.front();
    segs->removeApp(1, id);
    JpegSegment s;
    s.marker = 0xE1;
    s.payload = id + tiff;
    if (s.payload.size() > JpegSegments::MaxPayloadSize) return jpeg;  // EXIF must fit into one segment
    segs->segments().insert(segs->segments().begin() + position, s);
    return segs->join();
}

}  // namespace fr::io
