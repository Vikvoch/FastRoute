#include "core/importers/IgcImporter.h"

#include <QRegularExpression>

namespace fr::importers {

namespace {

bool allDigits(QStringView s) {
    for (QChar c : s)
        if (!c.isDigit()) return false;
    return !s.isEmpty();
}

std::optional<int> parseSignedInt(QStringView s) {
    bool ok = false;
    const int v = s.trimmed().toInt(&ok);
    if (!ok) return std::nullopt;
    return v;
}

}  // namespace

ParsedActivity IgcImporter::parse(const QByteArray& data) {
    ParsedActivity result;
    const QStringList lines = QString::fromLatin1(data).split(QRegularExpression(QStringLiteral("\r\n|\r|\n")));

    // Date (HFDTE header; normally before the first B record, but search the whole file).
    static const QRegularExpression dateRe(QStringLiteral("^HFDTE(?:DATE)?\\s*:?\\s*(\\d{2})(\\d{2})(\\d{2})"),
                                           QRegularExpression::CaseInsensitiveOption);
    std::optional<DateTime> date;
    for (const QString& line : lines) {
        const auto m = dateRe.match(line.trimmed());
        if (!m.hasMatch()) continue;
        const int day = m.captured(1).toInt();
        const int month = m.captured(2).toInt();
        const int yy = m.captured(3).toInt();
        const int year = yy < 80 ? 2000 + yy : 1900 + yy;
        if (QDate(year, month, day).isValid()) date = DateTime(year, month, day, 0, 0, 0, 0, DateTimeKind::Utc);
        break;
    }

    auto segment = std::make_shared<RouteSegment>();
    int64_t previousTimeOfDay = -1;
    int dayOffset = 0;
    for (const QString& rawLine : lines) {
        const QString line = rawLine.trimmed();
        if (line.size() < 35 || line[0] != QLatin1Char('B')) continue;
        const QStringView v(line);
        const QStringView timePart = v.mid(1, 6), latPart = v.mid(7, 7), lonPart = v.mid(15, 8);
        const QChar ns = line[14], ew = line[23], validity = line[24].toUpper();
        if (!allDigits(timePart) || !allDigits(latPart) || !allDigits(lonPart)) continue;
        if ((ns != QLatin1Char('N') && ns != QLatin1Char('S')) || (ew != QLatin1Char('E') && ew != QLatin1Char('W'))) continue;

        const int hh = timePart.mid(0, 2).toInt(), mm = timePart.mid(2, 2).toInt(), ss = timePart.mid(4, 2).toInt();
        if (hh > 23 || mm > 59 || ss > 59) continue;
        double latitude = latPart.mid(0, 2).toInt() + latPart.mid(2, 5).toInt() / 1000.0 / 60.0;
        double longitude = lonPart.mid(0, 3).toInt() + lonPart.mid(3, 5).toInt() / 1000.0 / 60.0;
        if (ns == QLatin1Char('S')) latitude = -latitude;
        if (ew == QLatin1Char('W')) longitude = -longitude;
        if (latitude == 0.0 && longitude == 0.0) continue;
        result.waypointCount++;

        const int64_t timeOfDay = hh * TimeSpan::TicksPerHour + mm * TimeSpan::TicksPerMinute + ss * TimeSpan::TicksPerSecond;
        if (previousTimeOfDay >= 0 && previousTimeOfDay - timeOfDay > 12 * TimeSpan::TicksPerHour) dayOffset++;
        previousTimeOfDay = timeOfDay;
        if (!date) continue;

        std::optional<double> altitude;
        const auto pressureAltitude = parseSignedInt(v.mid(25, 5));
        const auto gnssAltitude = parseSignedInt(v.mid(30, 5));
        if (validity == QLatin1Char('A') && gnssAltitude)
            altitude = *gnssAltitude;
        else if (pressureAltitude && *pressureAltitude != 0)
            altitude = *pressureAltitude;

        const DateTime time = date->addTicks(dayOffset * TimeSpan::TicksPerDay + timeOfDay);
        auto w = std::make_shared<Waypoint>(time, LongLat(longitude, latitude), altitude, std::nullopt, std::nullopt);
        if (ParsedActivity::appendWaypoint(*segment, w)) result.timedWaypointCount++;
    }
    if (!segment->waypoints().empty()) result.segments.push_back(segment);

    if (result.waypointCount == 0)
        result.errorMessage = QStringLiteral("The IGC file does not contain any position records (B records).");
    else if (!date)
        result.errorMessage = QStringLiteral("The IGC file does not contain a date (HFDTE header record).");
    return result;
}

}  // namespace fr::importers
