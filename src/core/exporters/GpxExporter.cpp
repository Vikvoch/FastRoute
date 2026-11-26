#include "core/exporters/GpxExporter.h"

#include "core/LapCollection.h"
#include "core/LapType.h"
#include "core/Route.h"
#include "core/RouteSegment.h"
#include "core/Session.h"
#include "core/Strings.h"
#include "core/exporters/ExportUtil.h"

#include <QXmlStreamWriter>

namespace fr::exporters {

using namespace detail;

void GpxExporter::exportGpx() {
    const Session& session = *session_;
    const Route& route = *session.route();
    const QString gpxNs = QStringLiteral("http://www.topografix.com/GPX/1/1");
    const QString stNs = QStringLiteral("urn:uuid:D0EB2ED5-49B6-44e3-B13C-CF15BE7DD7DD");
    const QString mrNs = QStringLiteral("http://www.matstroeng.se/quickroute/map-reading");
    const bool hasMapReadings = route.containsWaypointAttribute(WaypointAttribute::MapReadingDuration);

    QXmlStreamWriter w(outputStream_);
    w.setAutoFormatting(true);
    w.setAutoFormattingIndent(2);
    w.writeStartDocument();
    w.writeStartElement(QStringLiteral("gpx"));
    w.writeNamespace(stNs, QStringLiteral("st"));
    if (hasMapReadings) w.writeNamespace(mrNs, QStringLiteral("mr"));
    w.writeAttribute(QStringLiteral("version"), QStringLiteral("1.1"));
    w.writeAttribute(QStringLiteral("creator"), QStringLiteral("QuickRoute"));
    w.writeDefaultNamespace(gpxNs);

    // waypoints for the laps (gpx11Type.wpt)
    int lapNo = 0;
    for (const LapPtr& lap : *session.laps()) {
        if (lap->lapType() != LapType::Lap) continue;
        const WaypointPtr wp = route.createWaypointFromTime(lap->time());
        w.writeStartElement(QStringLiteral("wpt"));
        w.writeAttribute(QStringLiteral("lat"), netDecimal(wp->longLat().latitude()));
        w.writeAttribute(QStringLiteral("lon"), netDecimal(wp->longLat().longitude()));
        if (wp->altitude()) w.writeTextElement(QStringLiteral("ele"), netDecimal(*wp->altitude()));
        w.writeTextElement(QStringLiteral("time"), xmlDateTime(lap->time()));
        w.writeTextElement(QStringLiteral("name"), fr::format(Strings::LapX(), lapNo + 1));
        w.writeEndElement();
        lapNo++;
    }

    // track
    w.writeStartElement(QStringLiteral("trk"));
    for (const auto& segment : route.segments()) {
        w.writeStartElement(QStringLiteral("trkseg"));
        for (const auto& wp : segment->waypoints()) {
            w.writeStartElement(QStringLiteral("trkpt"));
            w.writeAttribute(QStringLiteral("lat"), netDecimal(wp->longLat().latitude()));
            w.writeAttribute(QStringLiteral("lon"), netDecimal(wp->longLat().longitude()));
            if (wp->altitude()) w.writeTextElement(QStringLiteral("ele"), netDecimal(*wp->altitude()));
            w.writeTextElement(QStringLiteral("time"), xmlDateTime(wp->time().toUniversalTime()));
            w.writeEndElement();
        }
        w.writeEndElement();
    }
    w.writeEndElement();

    // extensions
    w.writeStartElement(QStringLiteral("extensions"));
    w.writeStartElement(stNs, QStringLiteral("activity"));
    w.writeStartElement(stNs, QStringLiteral("heartRateTrack"));
    for (const auto& segment : route.segments()) {
        for (const auto& wp : segment->waypoints()) {
            if (!wp->heartRate()) continue;
            w.writeStartElement(stNs, QStringLiteral("heartRate"));
            w.writeAttribute(QStringLiteral("time"), isoTimeSecondsZ(wp->time().toUniversalTime()));
            w.writeAttribute(QStringLiteral("bpm"), netDouble(*wp->heartRate()));
            w.writeEndElement();
        }
    }
    w.writeEndElement();  // heartRateTrack
    bool hasSplits = false;
    for (const LapPtr& lap : *session.laps())
        if (lap->lapType() == LapType::Lap) hasSplits = true;
    if (hasSplits) {
        w.writeStartElement(stNs, QStringLiteral("splits"));
        for (const LapPtr& lap : *session.laps()) {
            if (lap->lapType() != LapType::Lap) continue;
            w.writeStartElement(stNs, QStringLiteral("split"));
            const OptPL pl = route.getParameterizedLocationFromTime(lap->time());
            const double distance = pl ? route.getAttributeFromParameterizedLocation(WaypointAttribute::Distance, *pl).value_or(0.0) : 0.0;
            w.writeAttribute(QStringLiteral("distance"), netDouble(distance));
            w.writeEndElement();
        }
        for (const LapPtr& lap : *session.laps()) {
            if (lap->lapType() != LapType::Lap) continue;
            w.writeStartElement(stNs, QStringLiteral("split"));
            w.writeAttribute(QStringLiteral("time"), netDouble(lap->time().subtract(route.firstWaypoint()->time()).totalSeconds()));
            w.writeEndElement();
        }
        w.writeEndElement();
    }
    w.writeEndElement();  // activity
    if (hasMapReadings) {
        const auto mapReadings = route.getMapReadingsList();
        if (mapReadings) {
            for (size_t i = 0; i + 1 < mapReadings->size(); i += 2) {
                w.writeStartElement(mrNs, QStringLiteral("map-reading"));
                w.writeAttribute(QStringLiteral("start"), isoTimeSecondsZ((*mapReadings)[i].toUniversalTime()));
                w.writeAttribute(QStringLiteral("end"), isoTimeSecondsZ((*mapReadings)[i + 1].toUniversalTime()));
                w.writeEndElement();
            }
        }
    }
    w.writeEndElement();  // extensions
    w.writeEndElement();  // gpx
    w.writeEndDocument();
}

}  // namespace fr::exporters
