#include "core/importers/PwxImporter.h"

#include "core/importers/ActivityImportUtil.h"

#include <QXmlStreamReader>

namespace fr::importers {

namespace {

struct PwxSample {
    std::optional<double> offset, heartRate, latitude, longitude, altitude;
};

PwxSample readSample(QXmlStreamReader& xml) {
    PwxSample s;
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isEndElement() && xml.name() == u"sample") break;
        if (!xml.isStartElement()) continue;
        const QString n = xml.name().toString();
        const auto v = ActivityImportUtil::parseDouble(xml.readElementText(QXmlStreamReader::IncludeChildElements));
        if (n == QLatin1String("timeoffset"))
            s.offset = v;
        else if (n == QLatin1String("hr"))
            s.heartRate = v;
        else if (n == QLatin1String("lat"))
            s.latitude = v;
        else if (n == QLatin1String("lon"))
            s.longitude = v;
        else if (n == QLatin1String("alt"))
            s.altitude = v;
    }
    return s;
}

// <segment>: returns (beginning, duration) from its summarydata.
std::pair<std::optional<double>, std::optional<double>> readSegment(QXmlStreamReader& xml) {
    std::optional<double> beginning, duration;
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isEndElement() && xml.name() == u"segment") break;
        if (!xml.isStartElement()) continue;
        if (xml.name() == u"beginning")
            beginning = ActivityImportUtil::parseDouble(xml.readElementText(QXmlStreamReader::IncludeChildElements));
        else if (xml.name() == u"duration")
            duration = ActivityImportUtil::parseDouble(xml.readElementText(QXmlStreamReader::IncludeChildElements));
    }
    return {beginning, duration};
}

DateTime addSeconds(const DateTime& t, double seconds) {
    return t.addTicks(static_cast<int64_t>(std::llround(seconds * TimeSpan::TicksPerSecond)));
}

}  // namespace

ParsedActivity PwxImporter::parse(const QByteArray& data) {
    ParsedActivity result;
    QXmlStreamReader xml(data);
    bool foundWorkout = false;

    while (!xml.atEnd()) {
        xml.readNext();
        if (!xml.isStartElement() || xml.name() != u"workout") continue;
        foundWorkout = true;

        std::optional<DateTime> startTime;
        std::vector<PwxSample> samples;
        std::vector<double> boundaries;
        while (!xml.atEnd()) {
            xml.readNext();
            if (xml.isEndElement() && xml.name() == u"workout") break;
            if (!xml.isStartElement()) continue;
            if (xml.name() == u"time") {
                startTime = ActivityImportUtil::parseXmlDateTime(xml.readElementText(QXmlStreamReader::IncludeChildElements));
            } else if (xml.name() == u"sample") {
                samples.push_back(readSample(xml));
            } else if (xml.name() == u"segment") {
                const auto [beginning, duration] = readSegment(xml);
                if (beginning) {
                    boundaries.push_back(*beginning);
                    if (duration) boundaries.push_back(*beginning + *duration);
                }
            } else if (xml.name() == u"summarydata" || xml.name() == u"athlete" || xml.name() == u"device") {
                xml.skipCurrentElement();  // workout summary: not needed (and contains <beginning>/<duration>)
            }
        }

        auto segment = std::make_shared<RouteSegment>();
        std::optional<double> lastHeartRate;
        for (const auto& s : samples) {
            std::optional<double> heartRate = s.heartRate;
            if (heartRate && *heartRate <= 0.0) heartRate.reset();
            if (!heartRate) heartRate = lastHeartRate;
            lastHeartRate = heartRate;
            if (!s.latitude || !s.longitude) continue;
            if (*s.latitude == 0.0 && *s.longitude == 0.0) continue;
            result.waypointCount++;
            if (!startTime || !s.offset) continue;
            auto w = std::make_shared<Waypoint>(addSeconds(*startTime, *s.offset), LongLat(*s.longitude, *s.latitude), s.altitude, heartRate,
                                                std::nullopt);
            if (ParsedActivity::appendWaypoint(*segment, w)) result.timedWaypointCount++;
        }
        if (!segment->waypoints().empty()) result.segments.push_back(segment);
        if (startTime)
            for (double b : boundaries) result.lapTimes.push_back(addSeconds(*startTime, b));
    }

    if (!foundWorkout)
        result.errorMessage = xml.hasError() ? QStringLiteral("The file is not a valid PWX file: %1").arg(xml.errorString())
                                             : QStringLiteral("The PWX file does not contain any workout.");
    else if (result.waypointCount == 0)
        result.errorMessage = QStringLiteral("The PWX file does not contain any GPS positions.");
    else if (result.timedWaypointCount == 0)
        result.errorMessage = QStringLiteral("The PWX file does not contain a workout start time.");
    return result;
}

}  // namespace fr::importers
