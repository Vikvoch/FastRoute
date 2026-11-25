#include "core/Foundation.h"

#include "core/GeneralMatrix.h"

#include <QRegularExpression>

namespace fr {

namespace {
constexpr int64_t JulianDayOfTick0 = 1721426;  // QDate(1,1,1).toJulianDay()

QDate dateFromTicks(int64_t ticks) { return QDate::fromJulianDay(JulianDayOfTick0 + ticks / TimeSpan::TicksPerDay); }

int64_t ticksFromDate(const QDate& d) { return (d.toJulianDay() - JulianDayOfTick0) * TimeSpan::TicksPerDay; }

int64_t ticksFromQDateTimeFields(const QDate& d, const QTime& t) {
    return ticksFromDate(d) + static_cast<int64_t>(t.msecsSinceStartOfDay()) * TimeSpan::TicksPerMillisecond;
}
}  // namespace

// ---------------------------------------------------------------------------
QString TimeSpan::toString() const {
    int64_t t = ticks_;
    QString s;
    if (t < 0) { s += '-'; t = -t; }
    const int64_t d = t / TicksPerDay;
    const int h = static_cast<int>((t / TicksPerHour) % 24);
    const int m = static_cast<int>((t / TicksPerMinute) % 60);
    const int sec = static_cast<int>((t / TicksPerSecond) % 60);
    const int64_t frac = t % TicksPerSecond;
    if (d) s += QString::number(d) + '.';
    s += QString("%1:%2:%3").arg(h, 2, 10, QChar('0')).arg(m, 2, 10, QChar('0')).arg(sec, 2, 10, QChar('0'));
    if (frac) s += '.' + QString("%1").arg(frac, 7, 10, QChar('0'));
    return s;
}

// ---------------------------------------------------------------------------
DateTime::DateTime(int year, int month, int day, int hour, int minute, int second, int millisecond, DateTimeKind kind)
    : ticks_(ticksFromDate(QDate(year, month, day)) + hour * TimeSpan::TicksPerHour + minute * TimeSpan::TicksPerMinute +
             second * TimeSpan::TicksPerSecond + millisecond * TimeSpan::TicksPerMillisecond),
      kind_(kind) {}

DateTime DateTime::utcNow() { return fromQDateTime(QDateTime::currentDateTimeUtc()); }
DateTime DateTime::now() { return fromQDateTime(QDateTime::currentDateTime()); }
DateTime DateTime::today() { return now().date(); }

DateTime DateTime::fromBinaryRaw(uint64_t dateData) {
    const int64_t ticks = static_cast<int64_t>(dateData & 0x3FFFFFFFFFFFFFFFULL);
    const unsigned k = static_cast<unsigned>(dateData >> 62);
    DateTimeKind kind = DateTimeKind::Unspecified;
    if (k == 1) kind = DateTimeKind::Utc;
    else if (k >= 2) kind = DateTimeKind::Local;
    return DateTime(ticks, kind);
}

uint64_t DateTime::toBinaryRaw() const {
    return static_cast<uint64_t>(ticks_) | (static_cast<uint64_t>(static_cast<int>(kind_)) << 62);
}

DateTime DateTime::fromQDateTime(const QDateTime& dt) {
    if (!dt.isValid()) return DateTime();
    if (dt.timeSpec() == Qt::UTC || dt.timeSpec() == Qt::OffsetFromUTC || dt.timeSpec() == Qt::TimeZone) {
        const QDateTime u = dt.toUTC();
        return DateTime(ticksFromQDateTimeFields(u.date(), u.time()), DateTimeKind::Utc);
    }
    return DateTime(ticksFromQDateTimeFields(dt.date(), dt.time()), DateTimeKind::Local);
}

QDateTime DateTime::toQDateTime() const {
    const QDate d = dateFromTicks(ticks_);
    const QTime t = QTime::fromMSecsSinceStartOfDay(static_cast<int>((ticks_ % TimeSpan::TicksPerDay) / TimeSpan::TicksPerMillisecond));
    if (kind_ == DateTimeKind::Utc) return QDateTime(d, t, QTimeZone::UTC);
    return QDateTime(d, t, QTimeZone::LocalTime);
}

DateTime DateTime::toUniversalTime() const {
    if (kind_ == DateTimeKind::Utc) return *this;
    const int64_t sub = ticks_ % TimeSpan::TicksPerMillisecond;
    const QDateTime u = toQDateTime().toUTC();
    return DateTime(ticksFromQDateTimeFields(u.date(), u.time()) + sub, DateTimeKind::Utc);
}

DateTime DateTime::toLocalTime() const {
    if (kind_ == DateTimeKind::Local) return *this;
    const int64_t sub = ticks_ % TimeSpan::TicksPerMillisecond;
    const QDate d = dateFromTicks(ticks_);
    const QTime t = QTime::fromMSecsSinceStartOfDay(static_cast<int>((ticks_ % TimeSpan::TicksPerDay) / TimeSpan::TicksPerMillisecond));
    const QDateTime l = QDateTime(d, t, QTimeZone::UTC).toLocalTime();
    return DateTime(ticksFromQDateTimeFields(l.date(), l.time()) + sub, DateTimeKind::Local);
}

int DateTime::year() const { return dateFromTicks(ticks_).year(); }
int DateTime::month() const { return dateFromTicks(ticks_).month(); }
int DateTime::day() const { return dateFromTicks(ticks_).day(); }

QString DateTime::toShortDateString() const { return QLocale::system().toString(dateFromTicks(ticks_), QLocale::ShortFormat); }
QString DateTime::toLongDateString() const { return QLocale::system().toString(dateFromTicks(ticks_), QLocale::LongFormat); }
QString DateTime::toShortTimeString() const {
    return QLocale::system().toString(QTime::fromMSecsSinceStartOfDay(static_cast<int>(timeOfDay().ticks() / TimeSpan::TicksPerMillisecond)),
                                      QLocale::ShortFormat);
}
QString DateTime::toLongTimeString() const {
    const QTime t = QTime::fromMSecsSinceStartOfDay(static_cast<int>(timeOfDay().ticks() / TimeSpan::TicksPerMillisecond));
    return QLocale::system().toString(t, QLocale::system().timeFormat(QLocale::LongFormat).remove(QRegularExpression("\\s*t+\\s*$")));
}
QString DateTime::toString() const { return toShortDateString() + ' ' + toLongTimeString(); }

QString DateTime::toIsoString(bool includeMilliseconds) const {
    const QDate d = dateFromTicks(ticks_);
    QString s = QString("%1-%2-%3T%4:%5:%6")
                    .arg(d.year(), 4, 10, QChar('0'))
                    .arg(d.month(), 2, 10, QChar('0'))
                    .arg(d.day(), 2, 10, QChar('0'))
                    .arg(hour(), 2, 10, QChar('0'))
                    .arg(minute(), 2, 10, QChar('0'))
                    .arg(second(), 2, 10, QChar('0'));
    if (includeMilliseconds) s += QString(".%1").arg(millisecond(), 3, 10, QChar('0'));
    if (kind_ == DateTimeKind::Utc) s += 'Z';
    return s;
}

std::optional<DateTime> DateTime::parseIso(const QString& input) {
    static const QRegularExpression re(
        R"(^\s*(\d{4})-(\d{2})-(\d{2})(?:[T ](\d{2}):(\d{2})(?::(\d{2})(?:[.,](\d+))?)?)?\s*(Z|[+-]\d{2}:?\d{2})?\s*$)");
    const auto m = re.match(input);
    if (!m.hasMatch()) return std::nullopt;
    const QDate d(m.captured(1).toInt(), m.captured(2).toInt(), m.captured(3).toInt());
    if (!d.isValid()) return std::nullopt;
    int64_t ticks = ticksFromDate(d) + m.captured(4).toLongLong() * TimeSpan::TicksPerHour +
                    m.captured(5).toLongLong() * TimeSpan::TicksPerMinute + m.captured(6).toLongLong() * TimeSpan::TicksPerSecond;
    QString frac = m.captured(7);
    if (!frac.isEmpty()) {
        frac = frac.left(7).leftJustified(7, '0');
        ticks += frac.toLongLong();
    }
    const QString zone = m.captured(8);
    if (zone.isEmpty()) return DateTime(ticks, DateTimeKind::Unspecified);
    if (zone != "Z") {
        QString z = zone;
        z.remove(':');
        const int sign = z.startsWith('-') ? -1 : 1;
        const int64_t offset = z.mid(1, 2).toLongLong() * TimeSpan::TicksPerHour + z.mid(3, 2).toLongLong() * TimeSpan::TicksPerMinute;
        ticks -= sign * offset;
    }
    return DateTime(ticks, DateTimeKind::Utc);
}

// ---------------------------------------------------------------------------
QString PointD::toString() const { return QString::number(x) + ", " + QString::number(y); }

Interval::Interval(double start, double end) : start_(start), end_(end) {
    if (end < start) throw Exception("End value must be less than start value.");
}
void Interval::setStart(double v) {
    if (end_ < v) throw Exception("Start value must be greater than end value.");
    start_ = v;
}
void Interval::setEnd(double v) {
    if (v < start_) throw Exception("End value must be less than start value.");
    end_ = v;
}

// ---------------------------------------------------------------------------
static const char* const kWaypointAttributeNames[] = {
    "Pace",      "HeartRate", "Altitude", "Speed",  "DirectionDeviationToNextLap", "ElapsedTime",         "Distance",
    "Inclination", "Direction", "Longitude", "Latitude", "PixelX", "PixelY", "MapReadingState", "MapReadingDuration",
    "PreviousMapReadingEnd", "NextMapReadingStart"};

QString toString(WaypointAttribute a) {
    const int i = static_cast<int>(a);
    if (i < 0 || i >= static_cast<int>(std::size(kWaypointAttributeNames))) return QString::number(i);
    return QString::fromLatin1(kWaypointAttributeNames[i]);
}

std::optional<WaypointAttribute> waypointAttributeFromString(const QString& s) {
    for (int i = 0; i < static_cast<int>(std::size(kWaypointAttributeNames)); i++)
        if (s == QLatin1String(kWaypointAttributeNames[i])) return static_cast<WaypointAttribute>(i);
    return std::nullopt;
}

// ---------------------------------------------------------------------------
PointD LongLat::project(const LongLat& o) const {
    const double lon0 = o.longitude() * M_PI / 180.0;
    const double lat0 = o.latitude() * M_PI / 180.0;
    const double lon = longitude_ * M_PI / 180.0;
    const double lat = latitude_ * M_PI / 180.0;
    return PointD(EarthRadius * std::cos(lat) * std::sin(lon - lon0),
                  EarthRadius * (std::cos(lat0) * std::sin(lat) - std::sin(lat0) * std::cos(lat) * std::cos(lon - lon0)));
}

LongLat LongLat::deproject(const PointD& c, const LongLat& o) {
    if (std::sqrt(c.x * c.x + c.y * c.y) < 1e-07) return LongLat(o.longitude(), o.latitude());
    LongLat result;
    const double rho = std::sqrt(c.x * c.x + c.y * c.y);
    const double cc = std::asin(rho / EarthRadius);
    const double lon0 = o.longitude() * M_PI / 180.0;
    const double lat0 = o.latitude() * M_PI / 180.0;
    result.setLatitude(std::asin(std::cos(cc) * std::sin(lat0) + c.y * std::sin(cc) * std::cos(lat0) / rho) / M_PI * 180.0);
    result.setLongitude(
        (lon0 + std::atan(c.x * std::sin(cc) / (rho * std::cos(lat0) * std::cos(cc) - c.y * std::sin(lat0) * std::sin(cc)))) / M_PI * 180.0);
    return result;
}

GeneralMatrix LongLat::to3DPoint() const {
    const double a = std::sin(M_PI / 2.0 + latitude_ / 180.0 * M_PI);
    const double b = std::cos(M_PI / 2.0 + latitude_ / 180.0 * M_PI);
    const double c = std::sin(longitude_ / 180.0 * M_PI);
    const double d = std::cos(longitude_ / 180.0 * M_PI);
    GeneralMatrix m(3, 1);
    m.setElement(0, 0, EarthRadius * a * d);
    m.setElement(1, 0, EarthRadius * a * c);
    m.setElement(2, 0, EarthRadius * b);
    return m;
}

QString LongLat::toString() const {
    auto part = [](double v, const char* pos, const char* neg, bool isNeg) {
        const double a = std::abs(v);
        const double deg = std::floor(a);
        const double min = std::floor(60.0 * (a - deg));
        const double sec = std::floor(std::fmod(3600.0 * (a - deg), 60.0));
        return QString("%1° %2' %3\" %4")
            .arg(deg, 0, 'f', 0)
            .arg(min, 2, 'f', 0, QChar('0'))
            .arg(sec, 2, 'f', 0, QChar('0'))
            .arg(isNeg ? neg : pos);
    };
    return part(latitude_, "N", "S", latitude_ < 0.0) + "   " + part(longitude_, "E", "W", longitude_ < 0.0);
}

// ---------------------------------------------------------------------------
QString format(const QString& fmt, const QStringList& args) {
    static const QRegularExpression re(R"(\{(\d+)(?::[^}]*)?\})");
    QString out;
    int last = 0;
    auto it = re.globalMatch(fmt);
    while (it.hasNext()) {
        const auto m = it.next();
        out += fmt.mid(last, m.capturedStart() - last);
        const int idx = m.captured(1).toInt();
        out += idx < args.size() ? args[idx] : m.captured(0);
        last = m.capturedEnd();
    }
    out += fmt.mid(last);
    return out;
}

QString formatNumber(double value, const QString& netFormat, const QLocale& locale) {
    // Decompose the custom format: [#,##]0[0...][.0...#...]
    const bool grouping = netFormat.contains(',');
    const int dot = netFormat.indexOf('.');
    const QString intPart = dot >= 0 ? netFormat.left(dot) : netFormat;
    const QString fracPart = dot >= 0 ? netFormat.mid(dot + 1) : QString();
    const int minInt = static_cast<int>(intPart.count('0'));
    const int minFrac = static_cast<int>(fracPart.count('0'));
    const int maxFrac = minFrac + static_cast<int>(fracPart.count('#'));

    // .NET rounds half away from zero.
    const double scale = std::pow(10.0, maxFrac);
    double rounded = std::round(std::abs(value) * scale) / scale;
    if (value < 0) rounded = -rounded;

    QLocale loc = locale;
    if (!grouping) loc.setNumberOptions(QLocale::OmitGroupSeparator);
    QString s = loc.toString(rounded, 'f', maxFrac);
    if (maxFrac > minFrac) {
        const QChar dp = loc.decimalPoint().at(0);
        const int dpPos = s.indexOf(dp);
        if (dpPos >= 0) {
            int keep = static_cast<int>(s.size());
            while (keep > dpPos + 1 + minFrac && s[keep - 1] == '0') keep--;
            if (keep == dpPos + 1) keep = dpPos;  // drop the separator
            s.truncate(keep);
        }
    }
    if (minInt > 1) {
        const bool neg = s.startsWith('-') || s.startsWith(loc.negativeSign());
        QString body = neg ? s.mid(1) : s;
        const QChar dp = loc.decimalPoint().at(0);
        int intLen = body.indexOf(dp);
        if (intLen < 0) intLen = static_cast<int>(body.size());
        if (intLen < minInt) body = QString(minInt - intLen, '0') + body;
        s = neg ? '-' + body : body;
    }
    if (s == "-0") s = "0";
    return s;
}

}  // namespace fr
