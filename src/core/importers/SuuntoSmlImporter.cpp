#include "core/importers/SuuntoSmlImporter.h"

#include "core/importers/ActivityImportUtil.h"

#include <QRegularExpression>
#include <QXmlStreamReader>

#include <algorithm>

namespace fr::importers {

namespace {

struct SmlSample {
    std::optional<DateTime> utc;
    std::optional<double> time;  // seconds since start
    std::optional<double> latitude, longitude;  // radians
    std::optional<double> altitude, gpsAltitude;
    std::optional<double> heartRate;  // Hz
    bool lap = false;
    std::optional<bool> pause;
};

bool nameIs(QStringView name, const char* expected) { return name.compare(QLatin1String(expected), Qt::CaseInsensitive) == 0; }

SmlSample readSample(QXmlStreamReader& xml) {
    SmlSample s;
    int eventsDepth = 0;
    bool inPause = false;
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isEndElement()) {
            const auto n = xml.name();
            if (nameIs(n, "Sample")) break;
            if (nameIs(n, "Events")) eventsDepth--;
            if (nameIs(n, "Pause")) inPause = false;
            continue;
        }
        if (!xml.isStartElement()) continue;
        const QString n = xml.name().toString();
        if (nameIs(n, "Events")) {
            eventsDepth++;
            continue;
        }
        if (eventsDepth > 0) {
            if (nameIs(n, "Lap"))
                s.lap = true;
            else if (nameIs(n, "Pause"))
                inPause = true;
            else if (inPause && nameIs(n, "State"))
                s.pause = xml.readElementText(QXmlStreamReader::IncludeChildElements).trimmed().compare(QLatin1String("true"), Qt::CaseInsensitive) == 0;
            continue;
        }
        const QString text = xml.readElementText(QXmlStreamReader::IncludeChildElements);
        if (nameIs(n, "UTC"))
            s.utc = ActivityImportUtil::parseXmlDateTime(text);
        else if (nameIs(n, "Time"))
            s.time = ActivityImportUtil::parseDouble(text);
        else if (nameIs(n, "Latitude"))
            s.latitude = ActivityImportUtil::parseDouble(text);
        else if (nameIs(n, "Longitude"))
            s.longitude = ActivityImportUtil::parseDouble(text);
        else if (nameIs(n, "Altitude"))
            s.altitude = ActivityImportUtil::parseDouble(text);
        else if (nameIs(n, "GPSAltitude"))
            s.gpsAltitude = ActivityImportUtil::parseDouble(text);
        else if (nameIs(n, "HR"))
            s.heartRate = ActivityImportUtil::parseDouble(text);
    }
    return s;
}

// Heart rate (bpm) at the given time from R-R intervals (beatTimes = cumulative beat times in seconds since
// the start, intervals in ms), averaging the intervals ending within +-2.5 s.
std::optional<double> heartRateFromRR(const std::vector<double>& beatTimes, const std::vector<double>& intervals, double t) {
    auto lo = std::lower_bound(beatTimes.begin(), beatTimes.end(), t - 2.5);
    auto hi = std::upper_bound(beatTimes.begin(), beatTimes.end(), t + 2.5);
    double sum = 0.0;
    int count = 0;
    for (auto it = lo; it != hi; ++it) {
        const double rr = intervals[static_cast<size_t>(it - beatTimes.begin())];
        if (rr <= 0.0) continue;
        sum += rr;
        count++;
    }
    if (count == 0) return std::nullopt;
    return 60000.0 / (sum / count);
}

}  // namespace

ParsedActivity SuuntoSmlImporter::parse(const QByteArray& data) {
    ParsedActivity result;
    QXmlStreamReader xml(data);
    std::vector<SmlSample> samples;
    std::optional<DateTime> headerDateTime;
    QString rrData;

    while (!xml.atEnd()) {
        xml.readNext();
        if (!xml.isStartElement()) continue;
        const auto n = xml.name();
        if (nameIs(n, "Sample")) {
            samples.push_back(readSample(xml));
        } else if (nameIs(n, "DateTime") && !headerDateTime) {
            headerDateTime = ActivityImportUtil::parseXmlDateTime(xml.readElementText(QXmlStreamReader::IncludeChildElements));
        } else if (nameIs(n, "R-R")) {
            while (!xml.atEnd()) {
                xml.readNext();
                if (xml.isEndElement() && nameIs(xml.name(), "R-R")) break;
                if (xml.isStartElement() && nameIs(xml.name(), "Data"))
                    rrData += QLatin1Char(' ') + xml.readElementText(QXmlStreamReader::IncludeChildElements);
            }
        }
    }
    if (xml.hasError() && samples.empty()) {
        result.errorMessage = QStringLiteral("The file is not a valid Suunto log: %1").arg(xml.errorString());
        return result;
    }

    // Start time (time = 0).
    std::optional<DateTime> startTime;
    for (const auto& s : samples)
        if (s.utc && s.time) {
            startTime = s.utc->addTicks(-static_cast<int64_t>(std::llround(*s.time * TimeSpan::TicksPerSecond)));
            break;
        }
    if (!startTime) startTime = headerDateTime;

    auto sampleTime = [&](const SmlSample& s) -> std::optional<DateTime> {
        if (s.utc) return s.utc;
        if (s.time && startTime) return startTime->addTicks(static_cast<int64_t>(std::llround(*s.time * TimeSpan::TicksPerSecond)));
        return std::nullopt;
    };

    const bool samplesHaveHeartRate = std::any_of(samples.begin(), samples.end(), [](const SmlSample& s) { return s.heartRate.has_value(); });
    std::vector<double> rrIntervals, rrBeatTimes;
    if (!samplesHaveHeartRate && startTime) {
        static const QRegularExpression separators(QStringLiteral("[\\s,;]+"));
        double t = 0.0;
        for (const QString& v : rrData.split(separators, Qt::SkipEmptyParts)) {
            const auto rr = ActivityImportUtil::parseDouble(v);
            if (!rr) continue;
            t += *rr / 1000.0;
            rrIntervals.push_back(*rr);
            rrBeatTimes.push_back(t);
        }
    }

    std::optional<double> lastHeartRate, lastAltitude;
    auto segment = std::make_shared<RouteSegment>();
    for (const auto& s : samples) {
        const auto time = sampleTime(s);
        if (s.heartRate && *s.heartRate > 0.0) lastHeartRate = *s.heartRate * 60.0;
        if (s.altitude) lastAltitude = s.altitude;
        if (s.pause && *s.pause) {
            if (!segment->waypoints().empty()) result.segments.push_back(segment);
            segment = std::make_shared<RouteSegment>();
        }
        if (s.lap && time) result.lapTimes.push_back(*time);
        if (!s.latitude || !s.longitude) continue;
        result.waypointCount++;
        if (!time) continue;
        std::optional<double> heartRate = lastHeartRate;
        if (!rrIntervals.empty()) heartRate = heartRateFromRR(rrBeatTimes, rrIntervals, (*time - *startTime).totalSeconds());
        const std::optional<double> altitude = lastAltitude ? lastAltitude : s.gpsAltitude;
        auto w = std::make_shared<Waypoint>(*time, LongLat(*s.longitude * 180.0 / M_PI, *s.latitude * 180.0 / M_PI), altitude, heartRate,
                                            std::nullopt);
        if (ParsedActivity::appendWaypoint(*segment, w)) result.timedWaypointCount++;
    }
    if (!segment->waypoints().empty()) result.segments.push_back(segment);

    if (samples.empty())
        result.errorMessage = QStringLiteral("The file does not contain any Suunto samples.");
    else if (result.waypointCount == 0)
        result.errorMessage = QStringLiteral("The Suunto log does not contain any GPS positions.");
    else if (result.timedWaypointCount == 0)
        result.errorMessage = QStringLiteral("The Suunto log does not contain any times.");
    return result;
}

}  // namespace fr::importers
