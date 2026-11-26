#include "io/QuickRouteJpegExtensionData.h"

#include "core/Document.h"
#include "core/GeneralMatrix.h"
#include "core/Handle.h"
#include "core/IMarkerDrawer.h"
#include "core/Lap.h"
#include "core/LapCollection.h"
#include "core/MarkerType.h"
#include "core/Route.h"
#include "core/RouteSegment.h"
#include "core/Session.h"
#include "core/SessionCollection.h"
#include "core/SessionInfo.h"
#include "core/SessionPerson.h"
#include "core/SessionSettings.h"
#include "core/Strings.h"
#include "core/Waypoint.h"
#include "io/Exif.h"
#include "io/JpegSegments.h"

#include <QFile>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace fr::io {

namespace {

enum Tags : uint8_t {
    TagVersion = 1,
    TagMapCornerPositions,
    TagImageCornerPositions,
    TagMapLocationAndSizeInPixels,
    TagSessions,
    TagSession,
    TagRoute,
    TagHandles,
    TagProjectionOrigin,
    TagLaps,
    TagSessionInfo,
    TagMapReadingInfo
};
enum TimeType : uint8_t { TimeFull = 0, TimeDelta = 1 };
enum WaypointAttributeFlags : uint16_t { FlagPosition = 1, FlagTime = 2, FlagHeartRate = 4, FlagAltitude = 8 };

constexpr int64_t TicksMask = 0x3FFFFFFFFFFFFFFFLL;
constexpr int64_t TicksCeiling = 0x4000000000000000LL;

// Little-endian BinaryReader over a byte array.
class Reader {
public:
    explicit Reader(const QByteArray& d) : d_(d) {}
    qsizetype position() const { return pos_; }
    void setPosition(qsizetype p) { pos_ = p; }
    qsizetype length() const { return d_.size(); }
    template <typename T>
    T read() {
        if (pos_ + static_cast<qsizetype>(sizeof(T)) > d_.size())
            throw fr::Exception(QStringLiteral("Unexpected end of QuickRoute JPEG data."));
        T v;
        std::memcpy(&v, d_.constData() + pos_, sizeof(T));
        pos_ += sizeof(T);
        return v;
    }
    QByteArray readBytes(qsizetype n) {
        const QByteArray r = d_.mid(pos_, n);  // BinaryReader.ReadBytes returns fewer bytes at the end
        pos_ += r.size();
        return r;
    }

private:
    const QByteArray& d_;
    qsizetype pos_ = 0;
};

class Writer {
public:
    template <typename T>
    void write(T v) {
        char b[sizeof(T)];
        std::memcpy(b, &v, sizeof(T));
        d_.append(b, sizeof(T));
    }
    void writeBytes(const QByteArray& b) { d_.append(b); }
    const QByteArray& data() const { return d_; }

private:
    QByteArray d_;
};

// Convert.ToInt32(double): banker's rounding.
int32_t toInt32(double v) { return static_cast<int32_t>(std::nearbyint(v)); }

LongLat readLongLat(Reader& r) {
    LongLat ll;
    ll.setLongitude(static_cast<double>(r.read<int32_t>()) / 3600000.0);
    ll.setLatitude(static_cast<double>(r.read<int32_t>()) / 3600000.0);
    return ll;
}

void writeLongLat(const LongLat& ll, Writer& w) {
    w.write<int32_t>(toInt32(ll.longitude() * 3600000.0));
    w.write<int32_t>(toInt32(ll.latitude() * 3600000.0));
}

DateTime readTime(const DateTime& lastTime, Reader& r) {
    if (r.read<uint8_t>() == TimeFull) return dateTimeFromNetBinary(r.read<int64_t>());
    return lastTime.addSeconds(static_cast<double>(r.read<uint16_t>()) / 1000.0);
}

void writeTimeTypeAndTime(const DateTime& time, const DateTime& lastTime, Writer& w) {
    const int64_t ms = time.subtract(lastTime).ticks() / 10000;
    const TimeType type = ms <= 65535 ? TimeDelta : TimeFull;
    w.write<uint8_t>(type);
    if (type == TimeFull) w.write<int64_t>(dateTimeToNetBinary(time.toUniversalTime()));
    else w.write<uint16_t>(static_cast<uint16_t>(ms));  // original: (ushort) cast, wraps for negative deltas
}

QString readString(Reader& r) {
    const uint16_t count = r.read<uint16_t>();
    return QString::fromUtf8(r.readBytes(count));
}

void writeString(const QString& s, Writer& w) {
    // FastRoute: a null string is written as empty (the original threw on null).
    QByteArray b = s.toUtf8();
    if (b.size() > 65535) b.truncate(65535);
    w.write<uint16_t>(static_cast<uint16_t>(b.size()));
    w.writeBytes(b);
}

SessionPtr readSession(Reader& r, qsizetype length) {
    RoutePtr route;
    LapCollectionPtr lapCollection;
    std::optional<LongLat> projectionOrigin;
    std::vector<HandlePtr> handleCollection;
    bool haveHandles = false;
    SessionInfoPtr sessionInfo;
    std::optional<std::vector<DateTime>> mapReadings;
    const qsizetype start = r.position();
    while (r.position() - start < length) {
        const uint8_t tag = r.read<uint8_t>();
        const int64_t len = r.read<uint32_t>();
        switch (tag) {
        case TagRoute: {
            const uint16_t flags = r.read<uint16_t>();
            const uint16_t extraBytes = r.read<uint16_t>();
            std::vector<RouteSegmentPtr> segments;
            const uint32_t segmentCount = r.read<uint32_t>();
            DateTime lastTime = DateTime::minValue();
            for (uint32_t s = 0; s < segmentCount; ++s) {
                auto segment = std::make_shared<RouteSegment>();
                const uint32_t waypointCount = r.read<uint32_t>();
                segment->waypoints().reserve(waypointCount);
                for (uint32_t i = 0; i < waypointCount; ++i) {
                    auto waypoint = std::make_shared<Waypoint>();
                    waypoint->setLongLat(readLongLat(r));
                    waypoint->setTime(readTime(lastTime, r));
                    lastTime = waypoint->time();
                    if ((flags & FlagHeartRate) == FlagHeartRate) waypoint->setHeartRate(static_cast<double>(r.read<uint8_t>()));
                    if ((flags & FlagAltitude) == FlagAltitude) waypoint->setAltitude(static_cast<double>(r.read<int16_t>()));
                    r.setPosition(r.position() + extraBytes);
                    segment->waypoints().push_back(waypoint);
                }
                segments.push_back(segment);
            }
            route = std::make_shared<Route>(segments);
            break;
        }
        case TagHandles: {
            haveHandles = true;
            const uint32_t count = r.read<uint32_t>();
            const IMarkerDrawerPtr markerDrawer = SessionSettings::createDefaultMarkerDrawers()[MarkerType::Handle];
            for (uint32_t i = 0; i < count; ++i) {
                auto handle = std::make_shared<Handle>();
                GeneralMatrix m(3, 3);
                for (int j = 0; j < 9; ++j) m.setElement(j / 3, j % 3, r.read<double>());
                handle->setTransformationMatrix(m);
                const int segmentIndex = static_cast<int>(r.read<uint32_t>());
                const double value = r.read<double>();
                handle->setParameterizedLocation(ParameterizedLocation(segmentIndex, value));
                const double x = r.read<double>();
                const double y = r.read<double>();
                handle->setLocation(PointD(x, y));
                handle->setType(static_cast<Handle::HandleType>(r.read<int16_t>()));
                handle->setMarkerDrawer(markerDrawer);
                handleCollection.push_back(handle);
            }
            break;
        }
        case TagProjectionOrigin: projectionOrigin = readLongLat(r); break;
        case TagLaps: {
            lapCollection = std::make_shared<LapCollection>();
            const uint32_t count = r.read<uint32_t>();
            for (uint32_t i = 0; i < count; ++i) {
                auto lap = std::make_shared<Lap>();
                lap->setTime(dateTimeFromNetBinary(r.read<int64_t>()));
                lap->setLapType(static_cast<LapType>(r.read<uint8_t>()));
                lapCollection->add(lap);
            }
            break;
        }
        case TagSessionInfo: {
            sessionInfo = std::make_shared<SessionInfo>();
            auto person = std::make_shared<SessionPerson>();
            person->setName(readString(r));
            person->setClub(readString(r));
            person->setId(r.read<uint32_t>());
            sessionInfo->setPerson(person);
            sessionInfo->setDescription(readString(r));
            break;
        }
        case TagMapReadingInfo: {
            mapReadings = std::vector<DateTime>();
            DateTime lastTime = DateTime::minValue();
            const qsizetype p0 = r.position();
            while (r.position() - p0 < len) {
                const DateTime t = readTime(lastTime, r);
                mapReadings->push_back(t);
                lastTime = t;
            }
            break;
        }
        default: r.setPosition(r.position() + len); break;
        }
    }
    if (!route) throw fr::Exception(QStringLiteral("QuickRoute JPEG session without route data."));  // original: NullReferenceException
    if (mapReadings) route = std::make_shared<Route>(Route::addMapReadingWaypoints(route->segments(), *mapReadings));
    // FastRoute: a missing laps record yields an empty collection (the original passed null).
    if (!lapCollection) lapCollection = std::make_shared<LapCollection>();
    const GeneralMatrix initial = (haveHandles && !handleCollection.empty()) ? handleCollection.front()->transformationMatrix() : GeneralMatrix();
    auto session = std::make_shared<Session>(route, lapCollection, QSize(0, 0), initial, projectionOrigin, std::make_shared<SessionSettings>());
    for (const auto& h : handleCollection) session->addHandle(h);
    if (sessionInfo) session->setSessionInfo(sessionInfo);
    return session;
}

SessionCollectionPtr readSessions(Reader& r) {
    auto sessions = std::make_shared<SessionCollection>();
    const uint32_t count = r.read<uint32_t>();
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t tag = r.read<uint8_t>();
        const int64_t len = r.read<uint32_t>();
        if (tag == TagSession) sessions->add(readSession(r, len));
        else r.setPosition(r.position() + len);
    }
    return sessions;
}

QByteArray createSessionData(const Session& session, double percentualSize) {
    Writer w;
    {
        Writer w2;
        uint16_t flags = FlagPosition | FlagTime;
        const Route& route = *session.route();
        if (route.containsWaypointAttribute(WaypointAttribute::HeartRate)) flags |= FlagHeartRate;
        if (route.containsWaypointAttribute(WaypointAttribute::Altitude)) flags |= FlagAltitude;
        w2.write<uint16_t>(flags);
        w2.write<uint16_t>(0);
        w2.write<uint32_t>(static_cast<uint32_t>(route.segments().size()));
        for (const auto& segment : route.segments()) {
            w2.write<uint32_t>(static_cast<uint32_t>(segment->waypoints().size()));
            DateTime lastTime = DateTime::minValue();
            for (const auto& waypoint : segment->waypoints()) {
                writeLongLat(waypoint->longLat(), w2);
                writeTimeTypeAndTime(waypoint->time(), lastTime, w2);
                lastTime = waypoint->time();
                if (flags & FlagHeartRate) {
                    const double hr = waypoint->heartRate() ? std::min(std::max(*waypoint->heartRate(), 0.0), 255.0) : 0.0;
                    w2.write<uint8_t>(static_cast<uint8_t>(hr));
                }
                if (flags & FlagAltitude) {
                    const double alt = waypoint->altitude() ? std::min(std::max(*waypoint->altitude(), -32768.0), 32767.0) : 0.0;
                    w2.write<int16_t>(static_cast<int16_t>(alt));
                }
            }
        }
        w.write<uint8_t>(TagRoute);
        w.write<uint32_t>(static_cast<uint32_t>(w2.data().size()));
        w.writeBytes(w2.data());
    }
    {
        Writer w3;
        const auto handles = session.handles();
        w3.write<uint32_t>(static_cast<uint32_t>(handles.size()));
        const GeneralMatrix scale(std::vector<std::vector<double>>{{percentualSize, 0.0, 0.0}, {0.0, percentualSize, 0.0}, {0.0, 0.0, 1.0}});
        for (const auto& handle : handles) {
            const GeneralMatrix m = scale * handle->transformationMatrix();
            for (int j = 0; j < 3; ++j)
                for (int k = 0; k < 3; ++k) w3.write<double>(m.getElement(j, k));
            w3.write<uint32_t>(static_cast<uint32_t>(handle->parameterizedLocation().segmentIndex()));
            w3.write<double>(handle->parameterizedLocation().value());
            w3.write<double>(percentualSize * handle->location().x);
            w3.write<double>(percentualSize * handle->location().y);
            w3.write<int16_t>(static_cast<int16_t>(handle->type()));
        }
        w.write<uint8_t>(TagHandles);
        w.write<uint32_t>(static_cast<uint32_t>(w3.data().size()));
        w.writeBytes(w3.data());
    }
    w.write<uint8_t>(TagProjectionOrigin);
    w.write<uint32_t>(8);
    writeLongLat(session.projectionOrigin(), w);
    {
        Writer w4;
        const LapCollection& laps = *session.laps();
        w4.write<uint32_t>(static_cast<uint32_t>(laps.count()));
        for (const auto& lap : laps) {
            w4.write<int64_t>(dateTimeToNetBinary(lap->time().toUniversalTime()));
            w4.write<uint8_t>(static_cast<uint8_t>(lap->lapType()));
        }
        w.write<uint8_t>(TagLaps);
        w.write<uint32_t>(static_cast<uint32_t>(w4.data().size()));
        w.writeBytes(w4.data());
    }
    {
        Writer w5;
        const SessionInfoPtr info = session.sessionInfo();
        const SessionPersonPtr person = info->person() ? info->person() : std::make_shared<SessionPerson>();
        writeString(person->name(), w5);
        writeString(person->club(), w5);
        w5.write<uint32_t>(person->id());
        writeString(info->description(), w5);
        w.write<uint8_t>(TagSessionInfo);
        w.write<uint32_t>(static_cast<uint32_t>(w5.data().size()));
        w.writeBytes(w5.data());
    }
    const auto mapReadings = session.route()->getMapReadingsList();
    if (mapReadings) {
        Writer w6;
        const DateTime minValue = DateTime::minValue();  // never advanced, as in the original
        for (const DateTime& t : *mapReadings) writeTimeTypeAndTime(t, minValue, w6);
        w.write<uint8_t>(TagMapReadingInfo);
        w.write<uint32_t>(static_cast<uint32_t>(w6.data().size()));
        w.writeBytes(w6.data());
    }
    return w.data();
}

}  // namespace

// ---------------------------------------------------------------------------
DateTime dateTimeFromNetBinary(int64_t data) {
    if ((data & static_cast<int64_t>(0x8000000000000000ULL)) != 0) {
        // Local: stored ticks are UTC-based (ToBinary subtracted the offset).
        int64_t ticks = data & TicksMask;
        if (ticks > TicksCeiling - TimeSpan::TicksPerDay) ticks -= TicksCeiling;
        return DateTime(ticks, DateTimeKind::Utc).toLocalTime();
    }
    return DateTime::fromBinaryRaw(static_cast<uint64_t>(data));
}

int64_t dateTimeToNetBinary(const DateTime& t) { return static_cast<int64_t>(t.toBinaryRaw()); }

QuickRouteJpegExtensionDataPtr QuickRouteJpegExtensionData::fromQuickRouteDocument(const Document& document) {
    auto d = std::make_shared<QuickRouteJpegExtensionData>();
    d->version_ = QStringLiteral("1.0.0.0");
    d->sessions_ = document.sessions();
    d->percentualSize_ = 1.0;
    return d;
}

QuickRouteJpegExtensionDataPtr QuickRouteJpegExtensionData::fromQuickRouteDocument(const Document& document, const QRect& imageBounds,
                                                                                   const QRect& mapBounds, double percentualSize) {
    return fromQuickRouteDocument(document, document.sessions(), imageBounds, mapBounds, percentualSize);
}

QuickRouteJpegExtensionDataPtr QuickRouteJpegExtensionData::fromQuickRouteDocument(const Document& document, const SessionCollectionPtr& sessions,
                                                                                   const QRect& imageBounds, const QRect& mapBounds,
                                                                                   double percentualSize) {
    auto d = std::make_shared<QuickRouteJpegExtensionData>();
    d->version_ = QStringLiteral("1.0.0.0");
    d->imageCornerPositions_ = document.getImageCornersLongLat(imageBounds, mapBounds, percentualSize);
    d->mapCornerPositions_ = document.getMapCornersLongLat();
    d->mapLocationAndSizeInPixels_ = mapBounds;
    d->sessions_ = sessions;
    d->percentualSize_ = percentualSize;
    return d;
}

QuickRouteJpegExtensionDataPtr QuickRouteJpegExtensionData::fromJpegBytes(const QByteArray& jpeg) {
    const QByteArray payload = extractQuickRouteJpegData(jpeg);
    if (payload.isEmpty()) return nullptr;
    return parse(payload);
}

QuickRouteJpegExtensionDataPtr QuickRouteJpegExtensionData::fromJpegFile(const QString& fileName) {
    QFile f(fileName);
    if (!f.open(QIODevice::ReadOnly)) throw fr::Exception(QStringLiteral("Cannot open %1: %2").arg(fileName, f.errorString()));
    return fromJpegBytes(f.readAll());
}

QuickRouteJpegExtensionDataPtr QuickRouteJpegExtensionData::parse(const QByteArray& payload) {
    auto d = std::make_shared<QuickRouteJpegExtensionData>();
    d->percentualSize_ = 1.0;
    Reader r(payload);
    while (r.position() < r.length()) {
        const uint8_t tag = r.read<uint8_t>();
        const int64_t len = r.read<uint32_t>();
        switch (tag) {
        case TagVersion: {
            const int a = r.read<uint8_t>(), b = r.read<uint8_t>(), c = r.read<uint8_t>(), e = r.read<uint8_t>();
            d->version_ = QStringLiteral("%1.%2.%3.%4").arg(a).arg(b).arg(c).arg(e);
            break;
        }
        case TagMapCornerPositions:
            d->mapCornerPositions_.clear();
            for (int i = 0; i < 4; ++i) d->mapCornerPositions_.push_back(readLongLat(r));
            break;
        case TagImageCornerPositions:
            d->imageCornerPositions_.clear();
            for (int i = 0; i < 4; ++i) d->imageCornerPositions_.push_back(readLongLat(r));
            break;
        case TagMapLocationAndSizeInPixels: {
            const int x = r.read<uint16_t>(), y = r.read<uint16_t>(), w = r.read<uint16_t>(), h = r.read<uint16_t>();
            d->mapLocationAndSizeInPixels_ = QRect(x, y, w, h);
            break;
        }
        case TagSessions: d->sessions_ = readSessions(r); break;
        default: r.setPosition(r.position() + len); break;
        }
    }
    return d;
}

QByteArray QuickRouteJpegExtensionData::toBytes() const {
    Writer w;
    w.write<uint8_t>(TagVersion);
    w.write<uint32_t>(4);
    w.writeBytes(QByteArray("\x01\x00\x00\x00", 4));
    w.write<uint8_t>(TagImageCornerPositions);
    w.write<uint32_t>(32);
    for (const LongLat& ll : imageCornerPositions_) writeLongLat(ll, w);
    w.write<uint8_t>(TagMapCornerPositions);
    w.write<uint32_t>(32);
    for (const LongLat& ll : mapCornerPositions_) writeLongLat(ll, w);
    w.write<uint8_t>(TagMapLocationAndSizeInPixels);
    w.write<uint32_t>(8);
    w.write<uint16_t>(static_cast<uint16_t>(mapLocationAndSizeInPixels_.x()));
    w.write<uint16_t>(static_cast<uint16_t>(mapLocationAndSizeInPixels_.y()));
    w.write<uint16_t>(static_cast<uint16_t>(mapLocationAndSizeInPixels_.width()));
    w.write<uint16_t>(static_cast<uint16_t>(mapLocationAndSizeInPixels_.height()));
    Writer w2;
    w2.write<uint32_t>(sessions_ ? static_cast<uint32_t>(sessions_->count()) : 0u);
    if (sessions_) {
        for (const auto& session : *sessions_) {
            const QByteArray data = createSessionData(*session, percentualSize_);
            w2.write<uint8_t>(TagSession);
            w2.write<uint32_t>(static_cast<uint32_t>(data.size()));
            w2.writeBytes(data);
        }
    }
    w.write<uint8_t>(TagSessions);
    w.write<uint32_t>(static_cast<uint32_t>(w2.data().size()));
    w.writeBytes(w2.data());
    return w.data();
}

QByteArray QuickRouteJpegExtensionData::embedDataInImage(const QByteArray& sourceJpeg) const {
    return embedQuickRouteJpegData(sourceJpeg, toBytes());
}

QByteArray setQuickRouteExportExif(const QByteArray& jpeg, const Document& document, std::optional<double> jpegQuality) {
    ExifData exif = ExifData::fromJpeg(jpeg).value_or(ExifData(true));
    LongLat center;
    for (const LongLat& c : document.getMapCornersLongLat()) center = center + c / 4.0;
    exif.setGpsLongLat(center.longitude(), center.latitude());
    if (jpegQuality) exif.setJpegQuality(static_cast<int>(static_cast<uint8_t>(100.0 * *jpegQuality)));
    exif.setSoftware(QStringLiteral("FastRoute") + QLatin1Char(' ') + Document::getVersionString());
    return setJpegExif(jpeg, exif);
}

QByteArray embedQuickRouteExtension(const QByteArray& jpeg, const Document& document, const SessionCollectionPtr& sessions,
                                    const QRect& imageBounds, const QRect& mapBounds, double percentualSize) {
    return QuickRouteJpegExtensionData::fromQuickRouteDocument(document, sessions, imageBounds, mapBounds, percentualSize)
        ->embedDataInImage(jpeg);
}

}  // namespace fr::io
