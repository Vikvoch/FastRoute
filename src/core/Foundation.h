// FastRoute - foundation value types shared by every module.
//
// These mirror the .NET / QuickRoute value semantics closely so that ported
// algorithms behave identically (tick-accurate times, same rounding, etc.).
#pragma once

#include <QColor>
#include <QDateTime>
#include <QLocale>
#include <QPointF>
#include <QRectF>
#include <QString>
#include <QVariant>
#include <QStringList>
#include <QTimeZone>

#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <vector>

namespace fr {

// ---------------------------------------------------------------------------
// Exceptions
// ---------------------------------------------------------------------------
class Exception : public std::runtime_error {
public:
    explicit Exception(const QString& message) : std::runtime_error(message.toStdString()), msg_(message) {}
    const QString& message() const { return msg_; }

private:
    QString msg_;
};

// ---------------------------------------------------------------------------
// TimeSpan (100 ns ticks, like System.TimeSpan)
// ---------------------------------------------------------------------------
class TimeSpan {
public:
    static constexpr int64_t TicksPerMillisecond = 10000LL;
    static constexpr int64_t TicksPerSecond = 10000000LL;
    static constexpr int64_t TicksPerMinute = 600000000LL;
    static constexpr int64_t TicksPerHour = 36000000000LL;
    static constexpr int64_t TicksPerDay = 864000000000LL;

    constexpr TimeSpan() = default;
    constexpr explicit TimeSpan(int64_t ticks) : ticks_(ticks) {}
    constexpr TimeSpan(int hours, int minutes, int seconds)
        : ticks_(hours * TicksPerHour + minutes * TicksPerMinute + seconds * TicksPerSecond) {}
    constexpr TimeSpan(int days, int hours, int minutes, int seconds, int milliseconds = 0)
        : ticks_(days * TicksPerDay + hours * TicksPerHour + minutes * TicksPerMinute + seconds * TicksPerSecond +
                 milliseconds * TicksPerMillisecond) {}

    // .NET rounds FromSeconds etc. to the nearest millisecond.
    // .NET Framework: rounded to whole milliseconds, half away from zero.
    static TimeSpan fromMilliseconds(double ms) {
        return TimeSpan(static_cast<int64_t>(ms + (ms >= 0 ? 0.5 : -0.5)) * TicksPerMillisecond);
    }
    static TimeSpan fromSeconds(double s) { return fromMilliseconds(s * 1000.0); }
    static TimeSpan fromMinutes(double m) { return fromMilliseconds(m * 60000.0); }
    static TimeSpan fromHours(double h) { return fromMilliseconds(h * 3600000.0); }
    static TimeSpan fromDays(double d) { return fromMilliseconds(d * 86400000.0); }
    static constexpr TimeSpan fromTicks(int64_t t) { return TimeSpan(t); }
    static constexpr TimeSpan zero() { return TimeSpan(0); }

    constexpr int64_t ticks() const { return ticks_; }
    double totalMilliseconds() const { return static_cast<double>(ticks_) / TicksPerMillisecond; }
    double totalSeconds() const { return static_cast<double>(ticks_) / TicksPerSecond; }
    double totalMinutes() const { return static_cast<double>(ticks_) / TicksPerMinute; }
    double totalHours() const { return static_cast<double>(ticks_) / TicksPerHour; }
    double totalDays() const { return static_cast<double>(ticks_) / TicksPerDay; }
    int days() const { return static_cast<int>(ticks_ / TicksPerDay); }
    int hours() const { return static_cast<int>((ticks_ / TicksPerHour) % 24); }
    int minutes() const { return static_cast<int>((ticks_ / TicksPerMinute) % 60); }
    int seconds() const { return static_cast<int>((ticks_ / TicksPerSecond) % 60); }
    int milliseconds() const { return static_cast<int>((ticks_ / TicksPerMillisecond) % 1000); }
    TimeSpan duration() const { return TimeSpan(ticks_ < 0 ? -ticks_ : ticks_); }
    TimeSpan negate() const { return TimeSpan(-ticks_); }

    constexpr TimeSpan operator+(TimeSpan o) const { return TimeSpan(ticks_ + o.ticks_); }
    constexpr TimeSpan operator-(TimeSpan o) const { return TimeSpan(ticks_ - o.ticks_); }
    constexpr TimeSpan operator-() const { return TimeSpan(-ticks_); }
    TimeSpan& operator+=(TimeSpan o) { ticks_ += o.ticks_; return *this; }
    TimeSpan& operator-=(TimeSpan o) { ticks_ -= o.ticks_; return *this; }
    constexpr auto operator<=>(const TimeSpan&) const = default;

    // [-][d.]hh:mm:ss[.fffffff] like TimeSpan.ToString()
    QString toString() const;

private:
    int64_t ticks_ = 0;
};

// ---------------------------------------------------------------------------
// DateTime (100 ns ticks since 0001-01-01 + kind, like System.DateTime)
// ---------------------------------------------------------------------------
enum class DateTimeKind { Unspecified = 0, Utc = 1, Local = 2 };

class DateTime {
public:
    static constexpr int64_t MinTicks = 0;
    static constexpr int64_t MaxTicks = 3155378975999999999LL;

    constexpr DateTime() = default;
    constexpr explicit DateTime(int64_t ticks, DateTimeKind kind = DateTimeKind::Unspecified) : ticks_(ticks), kind_(kind) {}
    DateTime(int year, int month, int day, int hour = 0, int minute = 0, int second = 0, int millisecond = 0,
             DateTimeKind kind = DateTimeKind::Unspecified);

    static DateTime minValue() { return DateTime(MinTicks); }
    static DateTime maxValue() { return DateTime(MaxTicks); }
    static DateTime now();
    static DateTime utcNow();
    static DateTime today();

    // Internal .NET "dateData" encoding used by BinaryFormatter / DateTime.ToBinary for UTC/unspecified.
    static DateTime fromBinaryRaw(uint64_t dateData);
    uint64_t toBinaryRaw() const;

    // Conversions to/from Qt.
    static DateTime fromQDateTime(const QDateTime& dt);
    QDateTime toQDateTime() const;  // honours kind (Utc -> UTC, Local/Unspecified -> local time)

    constexpr int64_t ticks() const { return ticks_; }
    constexpr DateTimeKind kind() const { return kind_; }
    static DateTime specifyKind(DateTime dt, DateTimeKind kind) { return DateTime(dt.ticks_, kind); }

    DateTime toUniversalTime() const;
    DateTime toLocalTime() const;

    int year() const;
    int month() const;
    int day() const;
    int hour() const { return static_cast<int>((ticks_ / TimeSpan::TicksPerHour) % 24); }
    int minute() const { return static_cast<int>((ticks_ / TimeSpan::TicksPerMinute) % 60); }
    int second() const { return static_cast<int>((ticks_ / TimeSpan::TicksPerSecond) % 60); }
    int millisecond() const { return static_cast<int>((ticks_ / TimeSpan::TicksPerMillisecond) % 1000); }
    int dayOfWeek() const { return static_cast<int>((ticks_ / TimeSpan::TicksPerDay + 1) % 7); }  // 0 = Sunday
    DateTime date() const { return DateTime(ticks_ - ticks_ % TimeSpan::TicksPerDay, kind_); }
    TimeSpan timeOfDay() const { return TimeSpan(ticks_ % TimeSpan::TicksPerDay); }

    DateTime addTicks(int64_t t) const { return DateTime(ticks_ + t, kind_); }
    DateTime add(TimeSpan ts) const { return addTicks(ts.ticks()); }
    // .NET Framework semantics (QuickRoute 2.4 ran on .NET 2.0): the offset is rounded to whole
    // milliseconds, half away from zero, before being applied.
    DateTime addMilliseconds(double v) const {
        const int64_t ms = static_cast<int64_t>(v + (v >= 0 ? 0.5 : -0.5));
        return addTicks(ms * TimeSpan::TicksPerMillisecond);
    }
    DateTime addSeconds(double v) const { return addMilliseconds(v * 1000.0); }
    DateTime addMinutes(double v) const { return addMilliseconds(v * 60000.0); }
    DateTime addHours(double v) const { return addMilliseconds(v * 3600000.0); }
    DateTime addDays(double v) const { return addMilliseconds(v * 86400000.0); }
    TimeSpan subtract(DateTime o) const { return TimeSpan(ticks_ - o.ticks_); }
    DateTime subtract(TimeSpan ts) const { return addTicks(-ts.ticks()); }

    DateTime operator+(TimeSpan ts) const { return add(ts); }
    DateTime operator-(TimeSpan ts) const { return subtract(ts); }
    TimeSpan operator-(DateTime o) const { return subtract(o); }
    DateTime& operator+=(TimeSpan ts) { ticks_ += ts.ticks(); return *this; }
    DateTime& operator-=(TimeSpan ts) { ticks_ -= ts.ticks(); return *this; }

    // Like .NET: comparisons ignore Kind.
    bool operator==(const DateTime& o) const { return ticks_ == o.ticks_; }
    auto operator<=>(const DateTime& o) const { return ticks_ <=> o.ticks_; }

    // Culture-dependent short/long strings (uses QLocale::system()).
    QString toShortDateString() const;
    QString toLongDateString() const;
    QString toShortTimeString() const;
    QString toLongTimeString() const;
    QString toString() const;  // short date + long time
    // ISO 8601 / XML schema dateTime (e.g. GPX) "yyyy-MM-ddTHH:mm:ss[.fff]Z"
    QString toIsoString(bool includeMilliseconds = false) const;
    // Parses ISO 8601 / xsd:dateTime; returns UTC kind when a zone is present, otherwise Unspecified.
    static std::optional<DateTime> parseIso(const QString& s);

private:
    int64_t ticks_ = 0;
    DateTimeKind kind_ = DateTimeKind::Unspecified;
};

// ---------------------------------------------------------------------------
// Geometry value types
// ---------------------------------------------------------------------------
struct PointD {
    double x = 0.0;
    double y = 0.0;
    constexpr PointD() = default;
    constexpr PointD(double x_, double y_) : x(x_), y(y_) {}
    // Accessors mirroring the C# property names.
    constexpr double X() const { return x; }
    constexpr double Y() const { return y; }
    void setX(double v) { x = v; }
    void setY(double v) { y = v; }
    QPointF toQPointF() const { return QPointF(x, y); }
    static PointD fromQPointF(const QPointF& p) { return PointD(p.x(), p.y()); }
    QString toString() const;

    constexpr PointD operator+(const PointD& o) const { return PointD(x + o.x, y + o.y); }
    constexpr PointD operator-(const PointD& o) const { return PointD(x - o.x, y - o.y); }
    constexpr PointD operator*(double t) const { return PointD(t * x, t * y); }
    constexpr PointD operator/(double t) const { return PointD(x / t, y / t); }
    friend constexpr PointD operator*(double t, const PointD& p) { return PointD(t * p.x, t * p.y); }
    constexpr bool operator==(const PointD& o) const { return x == o.x && y == o.y; }
};

struct SizeD {
    double width = 0.0;
    double height = 0.0;
    constexpr SizeD() = default;
    constexpr SizeD(double w, double h) : width(w), height(h) {}
};

class RectangleD {
public:
    RectangleD() = default;
    RectangleD(double left, double top, double width, double height) : left_(left), top_(top), width_(width), height_(height) {}
    RectangleD(const PointD& location, const SizeD& size) : left_(location.x), top_(location.y), width_(size.width), height_(size.height) {}

    double left() const { return left_; }
    double top() const { return top_; }
    double right() const { return left_ + width_; }
    double bottom() const { return top_ + height_; }
    double width() const { return width_; }
    double height() const { return height_; }
    void setLeft(double v) { left_ = v; }
    void setTop(double v) { top_ = v; }
    void setWidth(double v) { if (v < 0.0) { left_ += v; width_ = std::abs(v); } else width_ = v; }
    void setHeight(double v) { if (v < 0.0) { top_ += v; height_ = std::abs(v); } else height_ = v; }
    SizeD size() const { return SizeD(width_, height_); }
    void setSize(const SizeD& s) { setWidth(s.width); setHeight(s.height); }
    PointD center() const { return PointD(left_ + width_ / 2.0, top_ + height_ / 2.0); }
    PointD upperLeft() const { return PointD(left_, top_); }
    PointD lowerLeft() const { return PointD(left_, top_ + height_); }
    PointD upperRight() const { return PointD(left_ + width_, top_); }
    PointD lowerRight() const { return PointD(left_ + width_, top_ + height_); }
    bool contains(const PointD& p) const { return p.x >= left_ && p.x <= right() && p.y >= top_ && p.y <= bottom(); }
    QRectF toQRectF() const { return QRectF(left_, top_, width_, height_); }

private:
    double left_ = 0.0, top_ = 0.0, width_ = 0.0, height_ = 0.0;
};

// Closed interval [start, end] (QuickRoute.BusinessEntities.Interval).
class Interval {
public:
    Interval() = default;
    Interval(double start, double end);
    double start() const { return start_; }
    double end() const { return end_; }
    void setStart(double v);
    void setEnd(double v);
    double length() const { return end_ - start_; }
    bool operator==(const Interval& o) const { return start_ == o.start_ && end_ == o.end_; }

private:
    double start_ = 0.0, end_ = 0.0;
};

// ---------------------------------------------------------------------------
// Enumerations shared everywhere (values identical to the C# enums; they are
// persisted as integers in .qrt files and settings).
// ---------------------------------------------------------------------------
enum class WaypointAttribute : int {
    Pace = 0,
    HeartRate,
    Altitude,
    Speed,
    DirectionDeviationToNextLap,
    ElapsedTime,
    Distance,
    Inclination,
    Direction,
    Longitude,
    Latitude,
    PixelX,
    PixelY,
    MapReadingState,
    MapReadingDuration,
    PreviousMapReadingEnd,
    NextMapReadingStart
};
QString toString(WaypointAttribute a);  // enum member name, e.g. "HeartRate"
std::optional<WaypointAttribute> waypointAttributeFromString(const QString& s);

enum class MapReadingState : int { NotReading = 0, StartReading, Reading, EndReading };

// ---------------------------------------------------------------------------
// LongLat (value type; setters normalise like the original)
// ---------------------------------------------------------------------------
class GeneralMatrix;

class LongLat {
public:
    static constexpr double EarthRadius = 6378200.0;

    LongLat() = default;
    LongLat(double longitude, double latitude) { setLongitude(longitude); setLatitude(latitude); }

    double longitude() const { return longitude_; }
    double latitude() const { return latitude_; }
    // C# '%' semantics (sign follows dividend) are reproduced with std::fmod.
    void setLongitude(double v) { longitude_ = std::fmod(v + 180.0, 360.0) - 180.0; }
    void setLatitude(double v) { latitude_ = std::fmod(v + 90.0, 180.0) - 90.0; }
    // Raw setters used by deserialisers (no normalisation, like field assignment).
    void setRaw(double longitude, double latitude) { longitude_ = longitude; latitude_ = latitude; }

    LongLat operator-(const LongLat& o) const { return LongLat(longitude_ - o.longitude_, latitude_ - o.latitude_); }
    LongLat operator+(const LongLat& o) const { return LongLat(longitude_ + o.longitude_, latitude_ + o.latitude_); }
    LongLat operator*(double t) const { return LongLat(t * longitude_, t * latitude_); }
    LongLat operator/(double t) const { return LongLat(longitude_ / t, latitude_ / t); }
    friend LongLat operator*(double t, const LongLat& p) { return p * t; }
    bool operator==(const LongLat& o) const { return longitude_ == o.longitude_ && latitude_ == o.latitude_; }

    // Orthographic projection around projectionOrigin (metres).
    PointD project(const LongLat& projectionOrigin) const;
    static LongLat deproject(const PointD& coordinate, const LongLat& projectionOrigin);
    GeneralMatrix to3DPoint() const;

    QString toString() const;  // e.g. 49° 59' 12" N   15° 44' 03" E

private:
    double longitude_ = 0.0;
    double latitude_ = 0.0;
};

// ---------------------------------------------------------------------------
// ParameterizedLocation: (segment index, fractional waypoint index)
// ---------------------------------------------------------------------------
class ParameterizedLocation {
public:
    enum class Direction { Backward, Forward };

    constexpr ParameterizedLocation() = default;
    constexpr ParameterizedLocation(int segmentIndex, double value) : segmentIndex_(segmentIndex), value_(value) {}

    static constexpr ParameterizedLocation start() { return ParameterizedLocation(0, 0.0); }

    int segmentIndex() const { return segmentIndex_; }
    double value() const { return value_; }
    void setSegmentIndex(int v) { segmentIndex_ = v; }
    void setValue(double v) { value_ = v; }
    bool isNode() const { return value_ == std::floor(value_); }

    int compareTo(const ParameterizedLocation& o) const {
        if (segmentIndex_ != o.segmentIndex_) return segmentIndex_ < o.segmentIndex_ ? -1 : 1;
        if (value_ == o.value_) return 0;
        return value_ < o.value_ ? -1 : 1;
    }
    bool operator<(const ParameterizedLocation& o) const { return compareTo(o) < 0; }
    bool operator<=(const ParameterizedLocation& o) const { return compareTo(o) <= 0; }
    bool operator>(const ParameterizedLocation& o) const { return compareTo(o) > 0; }
    bool operator>=(const ParameterizedLocation& o) const { return compareTo(o) >= 0; }
    bool operator==(const ParameterizedLocation& o) const { return compareTo(o) == 0; }
    bool operator!=(const ParameterizedLocation& o) const { return compareTo(o) != 0; }
    ParameterizedLocation operator-(const ParameterizedLocation& o) const {
        if (*this <= o) return ParameterizedLocation(0, 0.0);
        if (segmentIndex_ == o.segmentIndex_) return ParameterizedLocation(0, value_ - o.value_);
        return ParameterizedLocation(segmentIndex_ - o.segmentIndex_, value_);
    }
    // C# operator++ returns a new PL at the next node.
    ParameterizedLocation nextNode() const { return ParameterizedLocation(segmentIndex_, std::floor(value_ + 1.0)); }
    ParameterizedLocation floor() const { return ParameterizedLocation(segmentIndex_, std::floor(value_)); }
    ParameterizedLocation ceiling() const { return ParameterizedLocation(segmentIndex_, std::ceil(value_)); }
    QString toString() const { return QString::number(segmentIndex_) + ", " + QString::number(value_); }

private:
    int segmentIndex_ = 0;
    double value_ = 0.0;
};
using OptPL = std::optional<ParameterizedLocation>;

// ---------------------------------------------------------------------------
// Formatting helpers (.NET-style)
// ---------------------------------------------------------------------------
// Replaces {0}, {1}, ... (optionally {0:fmt} - the format part is ignored) with the arguments.
QString format(const QString& fmt, const QStringList& args);
template <typename... Args>
QString format(const QString& fmt, const Args&... args) {
    QStringList list;
    (list.append(QVariant::fromValue(args).toString()), ...);
    return format(fmt, list);
}
// Emulates double.ToString("0.0#") style custom numeric formats for the common
// patterns used in QuickRoute: "0", "0.0", "0.00", "0.#", "0.0#", "#,##0", "00".
QString formatNumber(double value, const QString& netFormat, const QLocale& locale = QLocale());

// .NET Color.FromArgb(a, r, g, b) helper (QColor takes r, g, b, a).
inline QColor colorFromArgb(int a, int r, int g, int b) { return QColor(r, g, b, a); }
inline QColor colorFromArgb(int a, const QColor& c) { return QColor(c.red(), c.green(), c.blue(), a); }
// Color.ToArgb() / Color.FromArgb(int)
inline int32_t colorToArgb(const QColor& c) { return static_cast<int32_t>(c.rgba()); }
inline QColor colorFromArgbInt(int32_t argb) { return QColor::fromRgba(static_cast<QRgb>(argb)); }

}  // namespace fr
