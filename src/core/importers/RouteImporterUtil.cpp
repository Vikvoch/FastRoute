#include "core/importers/RouteImporterUtil.h"

#include "core/Lap.h"
#include "core/LapCollection.h"
#include "core/RouteSegment.h"
#include "core/Waypoint.h"

#include <QDateTime>
#include <QFile>
#include <QLocale>
#include <QRegularExpression>

namespace fr::importers {

LapCollectionPtr RouteImporterUtil::createLapsFromElapsedTimes(const DateTime& startTime, std::vector<double>& elapsedTimes,
                                                               const std::vector<RouteSegmentPtr>& routeSegments) {
    auto lapCollection = std::make_shared<LapCollection>();
    if (routeSegments.empty()) return lapCollection;
    size_t i = 0;
    for (size_t j = 0; j < elapsedTimes.size(); j++) {
        // Shift the remaining elapsed times by the gaps between the segments that the lap passes.
        while (startTime.addSeconds(elapsedTimes[j]) > routeSegments[i]->lastWaypoint()->time() && i < routeSegments.size() - 1) {
            const double gap =
                static_cast<double>(routeSegments[i + 1]->firstWaypoint()->time().ticks() - routeSegments[i]->lastWaypoint()->time().ticks()) /
                10000000.0;
            for (size_t k = j; k < elapsedTimes.size(); k++) elapsedTimes[k] += gap;
            i++;
        }
    }
    for (const double elapsedTime : elapsedTimes) {
        if (elapsedTime > 0.0) lapCollection->add(std::make_shared<Lap>(startTime.addSeconds(elapsedTime), LapType::Lap));
    }
    for (const auto& routeSegment : routeSegments) {
        lapCollection->add(std::make_shared<Lap>(routeSegment->firstWaypoint()->time(), LapType::Start));
        lapCollection->add(std::make_shared<Lap>(routeSegment->lastWaypoint()->time(), LapType::Stop));
    }
    return lapCollection;
}

// ---------------------------------------------------------------------------------------------------------
static std::optional<DateTime> parseTextualDateTime(const QString& input) {
    const QString s = input.trimmed();
    if (s.isEmpty()) return std::nullopt;
    // Time only ("12:34:56") -> today's date (like DateTime.Parse).
    static const QRegularExpression timeOnly(R"(^(\d{1,2}):(\d{2})(?::(\d{2})(?:[.,](\d+))?)?$)");
    const auto tm = timeOnly.match(s);
    if (tm.hasMatch()) {
        const int h = tm.captured(1).toInt(), m = tm.captured(2).toInt(), sec = tm.captured(3).toInt();
        if (h > 23 || m > 59 || sec > 59) return std::nullopt;
        DateTime dt = DateTime::today();
        int64_t ticks = dt.ticks() + h * TimeSpan::TicksPerHour + m * TimeSpan::TicksPerMinute + sec * TimeSpan::TicksPerSecond;
        QString frac = tm.captured(4);
        if (!frac.isEmpty()) ticks += frac.left(7).leftJustified(7, '0').toLongLong();
        return DateTime(ticks, DateTimeKind::Unspecified);
    }
    static const char* formats[] = {"yyyy-MM-dd HH:mm:ss", "yyyy-MM-dd H:mm:ss", "yyyy-MM-dd HH:mm", "yyyy-MM-dd",
                                    "yyyy/MM/dd HH:mm:ss", "yyyy/MM/dd",         "dd.MM.yyyy HH:mm:ss", "d.M.yyyy H:mm:ss",
                                    "dd.MM.yyyy",          "d.M.yyyy",           "M/d/yyyy h:mm:ss AP", "M/d/yyyy H:mm:ss",
                                    "M/d/yyyy",            "yyyyMMdd"};
    for (const char* f : formats) {
        const QDateTime q = QDateTime::fromString(s, QString::fromLatin1(f));
        if (q.isValid()) {
            const DateTime d = DateTime::fromQDateTime(q);
            return DateTime(d.ticks(), DateTimeKind::Unspecified);
        }
    }
    const QLocale locale = QLocale::system();
    for (const auto fmt : {QLocale::ShortFormat, QLocale::LongFormat}) {
        QDateTime q = locale.toDateTime(s, fmt);
        if (!q.isValid()) {
            const QDate d = locale.toDate(s, fmt);
            if (d.isValid()) q = QDateTime(d, QTime(0, 0));
        }
        if (q.isValid()) return DateTime(DateTime::fromQDateTime(q).ticks(), DateTimeKind::Unspecified);
    }
    const QDateTime q = QDateTime::fromString(s, Qt::TextDate);
    if (q.isValid()) return DateTime(DateTime::fromQDateTime(q).ticks(), DateTimeKind::Unspecified);
    return std::nullopt;
}

std::optional<DateTime> RouteImporterUtil::parseDateTime(const QString& s) {
    if (auto iso = DateTime::parseIso(s)) {
        if (iso->kind() == DateTimeKind::Utc) return iso->toLocalTime();
        return iso;
    }
    return parseTextualDateTime(s);
}

std::optional<DateTime> RouteImporterUtil::parseDateTimeToUtc(const QString& s) {
    if (auto iso = DateTime::parseIso(s)) return iso->toUniversalTime();
    if (auto dt = parseTextualDateTime(s)) return dt->toUniversalTime();
    return std::nullopt;
}

std::optional<DateTime> RouteImporterUtil::parseXmlDateTime(const QString& s) { return DateTime::parseIso(s); }

QString RouteImporterUtil::formatSortableDateTime(const DateTime& dt) {
    return QStringLiteral("%1-%2-%3 %4:%5:%6")
        .arg(dt.year(), 4, 10, QChar('0'))
        .arg(dt.month(), 2, 10, QChar('0'))
        .arg(dt.day(), 2, 10, QChar('0'))
        .arg(dt.hour(), 2, 10, QChar('0'))
        .arg(dt.minute(), 2, 10, QChar('0'))
        .arg(dt.second(), 2, 10, QChar('0'));
}

std::optional<TimeSpan> RouteImporterUtil::parseTimeSpan(const QString& input) {
    const QString s = input.trimmed();
    static const QRegularExpression daysOnly(R"(^(-)?(\d+)$)");
    auto m = daysOnly.match(s);
    if (m.hasMatch()) {
        const int64_t ticks = m.captured(2).toLongLong() * TimeSpan::TicksPerDay;
        return TimeSpan(m.captured(1).isEmpty() ? ticks : -ticks);
    }
    static const QRegularExpression re(R"(^(-)?(?:(\d+)\.)?(\d{1,2}):(\d{1,2})(?::(\d{1,2})(?:\.(\d{1,7}))?)?$)");
    m = re.match(s);
    if (!m.hasMatch()) return std::nullopt;
    const int h = m.captured(3).toInt(), min = m.captured(4).toInt(), sec = m.captured(5).toInt();
    if (h > 23 || min > 59 || sec > 59) return std::nullopt;
    int64_t ticks = m.captured(2).toLongLong() * TimeSpan::TicksPerDay + h * TimeSpan::TicksPerHour + min * TimeSpan::TicksPerMinute +
                    sec * TimeSpan::TicksPerSecond;
    if (!m.captured(6).isEmpty()) ticks += m.captured(6).leftJustified(7, '0').toLongLong();
    return TimeSpan(m.captured(1).isEmpty() ? ticks : -ticks);
}

std::optional<double> RouteImporterUtil::parseDouble(const QString& s) {
    bool ok = false;
    const double v = QLocale::c().toDouble(s.trimmed(), &ok);
    if (!ok) return std::nullopt;
    return v;
}

std::optional<double> RouteImporterUtil::parseLocalizedDouble(const QString& s) {
    QString t = s;
    t.replace(',', '.');
    return parseDouble(t);
}

QByteArray RouteImporterUtil::readAllBytes(const QString& fileName) {
    QFile file(fileName);
    if (!file.open(QIODevice::ReadOnly)) throw Exception(QStringLiteral("Could not open file %1: %2").arg(fileName, file.errorString()));
    return file.readAll();
}

QStringList RouteImporterUtil::readAllLines(const QString& fileName) {
    QByteArray bytes = readAllBytes(fileName);
    if (bytes.startsWith("\xEF\xBB\xBF")) bytes.remove(0, 3);
    const QString text = QString::fromUtf8(bytes);
    QStringList lines;
    qsizetype start = 0;
    const qsizetype n = text.size();
    qsizetype i = 0;
    while (i < n) {
        const QChar c = text[i];
        if (c == QLatin1Char('\r') || c == QLatin1Char('\n')) {
            lines.append(text.mid(start, i - start));
            if (c == QLatin1Char('\r') && i + 1 < n && text[i + 1] == QLatin1Char('\n')) i++;
            start = i + 1;
        }
        i++;
    }
    if (start < n) lines.append(text.mid(start));
    return lines;
}

}  // namespace fr::importers
