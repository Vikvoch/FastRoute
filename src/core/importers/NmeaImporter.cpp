#include "core/importers/NmeaImporter.h"

#include "core/importers/ActivityImportUtil.h"

#include <QRegularExpression>

#include <map>

namespace fr::importers {

namespace {

// "hhmmss[.sss]" -> ticks since midnight
std::optional<int64_t> parseTimeOfDay(const QString& s) {
    if (s.size() < 6) return std::nullopt;
    bool okHours = false, okMinutes = false;
    const int hh = s.mid(0, 2).toInt(&okHours), mm = s.mid(2, 2).toInt(&okMinutes);
    const auto sec = ActivityImportUtil::parseDouble(s.mid(4));
    if (!okHours || !okMinutes || !sec || hh > 23 || mm > 59 || *sec < 0.0 || *sec >= 61.0) return std::nullopt;
    return hh * TimeSpan::TicksPerHour + mm * TimeSpan::TicksPerMinute +
           static_cast<int64_t>(std::llround(*sec * 1000.0)) * TimeSpan::TicksPerMillisecond;
}

// "ddmm.mmmm" / "dddmm.mmmm" + hemisphere
std::optional<double> parseCoordinate(const QString& value, const QString& hemisphere) {
    if (value.isEmpty()) return std::nullopt;
    const auto v = ActivityImportUtil::parseDouble(value);
    if (!v) return std::nullopt;
    const double degrees = std::floor(*v / 100.0);
    double result = degrees + (*v - degrees * 100.0) / 60.0;
    if (hemisphere == QLatin1String("S") || hemisphere == QLatin1String("W"))
        result = -result;
    else if (hemisphere != QLatin1String("N") && hemisphere != QLatin1String("E"))
        return std::nullopt;
    return result;
}

struct Fix {
    double longitude = 0.0;
    double latitude = 0.0;
    bool hasPosition = false;
    std::optional<double> altitude;
};

struct PendingGga {
    int64_t timeOfDay;
    double longitude, latitude;
    std::optional<double> altitude;
};

}  // namespace

bool NmeaImporter::isChecksumValid(const QString& sentence) {
    const qsizetype star = sentence.lastIndexOf(QLatin1Char('*'));
    if (star < 0) return true;
    const QString hex = sentence.mid(star + 1, 2);
    bool ok = false;
    const int expected = hex.toInt(&ok, 16);
    if (!ok || hex.size() != 2) return false;
    int checksum = 0;
    for (qsizetype i = 1; i < star; i++) checksum ^= sentence[i].toLatin1();
    return checksum == expected;
}

ParsedActivity NmeaImporter::parse(const QByteArray& data) {
    ParsedActivity result;
    const QStringList lines = QString::fromLatin1(data).split(QRegularExpression(QStringLiteral("\r\n|\r|\n")));

    std::map<int64_t, Fix> fixes;  // key: UTC ticks
    std::optional<DateTime> currentDate;
    int64_t lastTimeOfDay = 0;
    std::vector<PendingGga> pending;  // GGA sentences before the first RMC
    int sentenceCount = 0;

    auto addGga = [&](int64_t tod, double lon, double lat, std::optional<double> alt) {
        if (tod + 12 * TimeSpan::TicksPerHour < lastTimeOfDay) currentDate = currentDate->addDays(1);
        lastTimeOfDay = tod;
        Fix& fix = fixes[currentDate->ticks() + tod];
        if (!fix.hasPosition) {
            fix.longitude = lon;
            fix.latitude = lat;
            fix.hasPosition = true;
        }
        if (alt) fix.altitude = alt;
    };

    for (const QString& rawLine : lines) {
        const qsizetype dollar = rawLine.indexOf(QLatin1Char('$'));
        if (dollar < 0) continue;
        const QString sentence = rawLine.mid(dollar).trimmed();
        if (!isChecksumValid(sentence)) continue;
        const qsizetype star = sentence.lastIndexOf(QLatin1Char('*'));
        const QStringList f = (star >= 0 ? sentence.left(star) : sentence).split(QLatin1Char(','));
        if (f.isEmpty() || f[0].size() != 6) continue;
        const QString type = f[0].mid(3);

        if (type == QLatin1String("RMC") && f.size() >= 10) {
            sentenceCount++;
            if (f[2] != QLatin1String("A")) continue;
            const auto tod = parseTimeOfDay(f[1]);
            const auto lat = parseCoordinate(f[3], f[4]);
            const auto lon = parseCoordinate(f[5], f[6]);
            const QString d = f[9];
            if (!tod || !lat || !lon || d.size() != 6) continue;
            const int day = d.mid(0, 2).toInt(), month = d.mid(2, 2).toInt(), yy = d.mid(4, 2).toInt();
            const int year = yy < 80 ? 2000 + yy : 1900 + yy;
            if (!QDate(year, month, day).isValid()) continue;
            const DateTime date(year, month, day, 0, 0, 0, 0, DateTimeKind::Utc);
            if (!currentDate) {
                // Resolve GGA sentences logged before the first RMC.
                for (const auto& g : pending) {
                    currentDate = g.timeOfDay > *tod + 12 * TimeSpan::TicksPerHour ? date.addDays(-1) : date;
                    lastTimeOfDay = g.timeOfDay;
                    addGga(g.timeOfDay, g.longitude, g.latitude, g.altitude);
                }
                pending.clear();
            }
            currentDate = date;
            lastTimeOfDay = *tod;
            Fix& fix = fixes[date.ticks() + *tod];
            fix.longitude = *lon;
            fix.latitude = *lat;
            fix.hasPosition = true;
        } else if (type == QLatin1String("GGA") && f.size() >= 10) {
            sentenceCount++;
            bool qualityOk = false;
            const int quality = f[6].toInt(&qualityOk);
            if (!qualityOk || quality == 0) continue;
            const auto tod = parseTimeOfDay(f[1]);
            const auto lat = parseCoordinate(f[2], f[3]);
            const auto lon = parseCoordinate(f[4], f[5]);
            if (!tod || !lat || !lon) continue;
            const auto alt = ActivityImportUtil::parseDouble(f[9]);
            if (currentDate)
                addGga(*tod, *lon, *lat, alt);
            else
                pending.push_back({*tod, *lon, *lat, alt});
        }
    }

    result.waypointCount = static_cast<int>(fixes.size() + pending.size());
    auto segment = std::make_shared<RouteSegment>();
    for (const auto& [ticks, fix] : fixes) {
        if (!fix.hasPosition) continue;
        auto w = std::make_shared<Waypoint>(DateTime(ticks, DateTimeKind::Utc), LongLat(fix.longitude, fix.latitude), fix.altitude,
                                            std::nullopt, std::nullopt);
        if (ParsedActivity::appendWaypoint(*segment, w)) result.timedWaypointCount++;
    }
    if (!segment->waypoints().empty()) result.segments.push_back(segment);

    if (sentenceCount == 0)
        result.errorMessage = QStringLiteral("The file does not contain any NMEA RMC or GGA sentences.");
    else if (result.waypointCount == 0)
        result.errorMessage = QStringLiteral("The NMEA file does not contain any valid position fixes.");
    else if (result.timedWaypointCount == 0)
        result.errorMessage = QStringLiteral("The NMEA file does not contain any dates (RMC sentences).");
    return result;
}

}  // namespace fr::importers
