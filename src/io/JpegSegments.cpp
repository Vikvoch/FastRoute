#include "io/JpegSegments.h"

#include <algorithm>

namespace fr::io {

namespace {
inline uint8_t byteAt(const QByteArray& d, qsizetype i) { return static_cast<uint8_t>(d.at(i)); }
}  // namespace

bool JpegSegment::hasLength() const {
    return !(marker == 0xD8 || marker == 0xD9 || marker == 0x01 || (marker >= 0xD0 && marker <= 0xD7));
}

bool JpegSegments::isJpeg(const QByteArray& data) {
    return data.size() >= 3 && byteAt(data, 0) == 0xFF && byteAt(data, 1) == 0xD8 && byteAt(data, 2) == 0xFF;
}

std::optional<JpegSegments> JpegSegments::parse(const QByteArray& jpeg) {
    if (jpeg.size() < 4 || byteAt(jpeg, 0) != 0xFF || byteAt(jpeg, 1) != 0xD8) return std::nullopt;
    JpegSegments r;
    qsizetype i = 2;
    const qsizetype n = jpeg.size();
    while (i < n) {
        if (byteAt(jpeg, i) != 0xFF) return std::nullopt;
        const qsizetype start = i;
        while (i < n && byteAt(jpeg, i) == 0xFF) ++i;  // fill bytes
        if (i >= n) return std::nullopt;
        JpegSegment seg;
        seg.marker = byteAt(jpeg, i);
        seg.offset = start;
        ++i;
        if (seg.marker == 0xD9) {  // EOI without SOS
            r.tail_ = jpeg.mid(start);
            return r;
        }
        if (seg.hasLength()) {
            if (i + 2 > n) return std::nullopt;
            const int len = (byteAt(jpeg, i) << 8) | byteAt(jpeg, i + 1);
            if (len < 2 || i + len > n) return std::nullopt;
            seg.payload = jpeg.mid(i + 2, len - 2);
            i += len;
        }
        const bool sos = seg.marker == 0xDA;
        r.segments_.push_back(std::move(seg));
        if (sos) {
            r.tail_ = jpeg.mid(i);
            return r;
        }
    }
    return r;
}

QByteArray JpegSegments::join() const {
    QByteArray out;
    qsizetype size = 2 + tail_.size();
    for (const auto& s : segments_) size += 4 + s.payload.size();
    out.reserve(size);
    out.append('\xFF').append('\xD8');
    for (const auto& s : segments_) {
        out.append('\xFF').append(static_cast<char>(s.marker));
        if (s.hasLength()) {
            const int len = static_cast<int>(s.payload.size()) + 2;
            out.append(static_cast<char>((len >> 8) & 0xFF)).append(static_cast<char>(len & 0xFF));
            out.append(s.payload);
        }
    }
    out.append(tail_);
    return out;
}

std::vector<int> JpegSegments::findApp(int n, const QByteArray& identifier) const {
    std::vector<int> r;
    for (int i = 0; i < static_cast<int>(segments_.size()); ++i) {
        const auto& s = segments_[static_cast<size_t>(i)];
        if (s.appIndex() == n && (identifier.isEmpty() || s.startsWith(identifier))) r.push_back(i);
    }
    return r;
}

QByteArray JpegSegments::appData(int n, const QByteArray& identifier) const {
    QByteArray r;
    for (int i : findApp(n, identifier)) r.append(segments_[static_cast<size_t>(i)].payload.mid(identifier.size()));
    return r;
}

int JpegSegments::removeApp(int n, const QByteArray& identifier) {
    const auto before = segments_.size();
    segments_.erase(std::remove_if(segments_.begin(), segments_.end(),
                                   [&](const JpegSegment& s) {
                                       return s.appIndex() == n && (identifier.isEmpty() || s.startsWith(identifier));
                                   }),
                    segments_.end());
    return static_cast<int>(before - segments_.size());
}

void JpegSegments::insertApp(int position, int n, const QByteArray& identifier, const QByteArray& data) {
    position = std::clamp(position, 0, static_cast<int>(segments_.size()));
    const qsizetype chunk = MaxPayloadSize - identifier.size();
    qsizetype done = 0;
    std::vector<JpegSegment> add;
    do {
        JpegSegment s;
        s.marker = static_cast<uint8_t>(0xE0 + n);
        const qsizetype len = std::min(chunk, data.size() - done);
        s.payload = identifier + data.mid(done, len);
        done += len;
        add.push_back(std::move(s));
    } while (done < data.size());
    segments_.insert(segments_.begin() + position, add.begin(), add.end());
}

int JpegSegments::positionAfterLeadingApp0() const {
    int i = 0;
    while (i < static_cast<int>(segments_.size()) && segments_[static_cast<size_t>(i)].marker == 0xE0) ++i;
    return i;
}

void JpegSegments::replaceApp(int n, const QByteArray& identifier, const QByteArray& data, int position) {
    if (position < 0) {
        const auto existing = findApp(n, identifier);
        position = existing.empty() ? -1 : existing.front();
    }
    removeApp(n, identifier);
    if (position < 0) position = positionAfterLeadingApp0();
    insertApp(position, n, identifier, data);
}

QByteArray quickRouteJpegIdentifier() { return QByteArrayLiteral("QuickRoute"); }

bool hasJfifHeader(const QByteArray& d) {
    return d.size() >= 11 && byteAt(d, 0) == 0xFF && byteAt(d, 1) == 0xD8 && byteAt(d, 2) == 0xFF && byteAt(d, 3) == 0xE0 &&
           d.mid(6, 5) == QByteArray("JFIF\0", 5);
}

QByteArray extractQuickRouteJpegData(const QByteArray& jpeg) {
    const QByteArray id = quickRouteJpegIdentifier();
    const qsizetype n = jpeg.size();
    QByteArray out;
    if (n < 2 || byteAt(jpeg, 0) != 0xFF || byteAt(jpeg, 1) != 0xD8) return out;
    qsizetype pos = 2;
    while (pos < n) {
        if (pos + 2 > n) break;
        const uint8_t m0 = byteAt(jpeg, pos), m1 = byteAt(jpeg, pos + 1);
        pos += 2;
        if (m0 != 0xFF) break;
        if (m1 == 0xE0) {
            if (pos + 2 > n) break;
            const int len = byteAt(jpeg, pos + 1) + 256 * byteAt(jpeg, pos);
            pos += 2;
            if (len >= 2 + id.size()) {
                const bool match = jpeg.mid(pos, id.size()) == id;
                pos += id.size();
                if (match) {
                    out.append(jpeg.mid(pos, len - 2 - id.size()));
                    pos += len - 2 - id.size();
                    continue;
                }
                pos += len - 2 - id.size();
                if (!out.isEmpty()) break;
            } else {
                pos += len - 2;
                if (!out.isEmpty()) break;
            }
        } else if (!out.isEmpty()) {
            break;
        }
        // Like the original, other markers are not skipped: the next iteration reads their length
        // bytes as a marker, which normally ends the loop.
    }
    return out;
}

QByteArray embedQuickRouteJpegData(const QByteArray& src, const QByteArray& data) {
    const QByteArray id = quickRouteJpegIdentifier();
    const qsizetype n = src.size();
    if (n < 6 || byteAt(src, 0) != 0xFF || byteAt(src, 1) != 0xD8 || byteAt(src, 2) != 0xFF || byteAt(src, 3) != 0xE0) return {};
    int len = byteAt(src, 5) + 256 * byteAt(src, 4);
    qsizetype pos = 4 + len;
    if (pos > n) return {};
    QByteArray out;
    out.reserve(n + data.size() + 64);
    out.append(src.left(pos));
    const int maxChunk = 65523;
    qsizetype remaining = data.size();
    do {
        const int chunk = static_cast<int>(std::min<qsizetype>(remaining, maxChunk));
        out.append('\xFF').append('\xE0');
        out.append(static_cast<char>((chunk + 12) / 256)).append(static_cast<char>((chunk + 12) % 256));
        out.append(id);
        out.append(data.mid(data.size() - remaining, chunk));
        remaining -= chunk;
    } while (remaining > 0);
    while (pos < n) {
        if (pos + 2 > n || byteAt(src, pos) != 0xFF || byteAt(src, pos + 1) != 0xE0) {
            out.append(src.mid(pos));
            break;
        }
        if (pos + 4 > n) {
            out.append(src.mid(pos));
            break;
        }
        len = byteAt(src, pos + 3) + 256 * byteAt(src, pos + 2);
        bool match = true;
        if (len >= 2 + id.size()) match = src.mid(pos + 4, id.size()) == id;
        else match = false;
        if (match) {
            pos += 2 + len;  // drop old QuickRoute segment
        } else {
            out.append(src.mid(pos, len + 2));
            pos += len + 2;
        }
    }
    return out;
}

}  // namespace fr::io
