#include "core/exporters/RouteDataExporter.h"

#include "core/ExternalRoutePropertyRetriever.h"
#include "core/Route.h"
#include "core/RouteSegment.h"
#include "core/Session.h"
#include "core/exporters/ExportUtil.h"
#include "core/routeproperties/RoutePropertyCacheManager.h"
#include "core/routeproperties/RoutePropertyTypes.h"

#include <QXmlStreamWriter>

namespace fr::exporters {

namespace {
// RouteDataExporter.Formatter: invariant doubles, ISO UTC times, time spans as seconds, "-" for null.
class Formatter : public rp::IFormatProvider {
public:
    QString format(const QString& fmt, const rp::RoutePropertyValue& arg) const override {
        if (rp::isNull(arg)) return QStringLiteral("-");
        if (auto d = std::get_if<double>(&arg)) return detail::netDouble(*d);
        if (auto dt = std::get_if<DateTime>(&arg)) return detail::isoTimeWithTrimmedFraction(dt->toUniversalTime());
        if (auto t = std::get_if<TimeSpan>(&arg)) return format(fmt, t->totalSeconds());
        if (auto i = std::get_if<int>(&arg)) return QString::number(*i);  // int.ToString(format, provider)
        return rp::formatValueDefault(QString(), arg);                    // arg.ToString()
    }
};

QString camelCase(const QString& s) {
    if (s.isEmpty()) return s;
    return s.left(1).toLower() + s.mid(1);
}
}  // namespace

void RouteDataExporter::exportRouteData() {
    const Route& route = *session_->route();
    QXmlStreamWriter w(outputStream_);
    w.setAutoFormatting(true);
    w.setAutoFormattingIndent(2);
    const Formatter formatter;
    const auto cacheManager = std::make_shared<rp::RoutePropertyCacheManager>();
    const auto& types = settings_->routePropertyTypes();
    w.writeStartDocument();
    w.writeStartElement(QStringLiteral("Route"));
    int segmentIndex = 0;
    for (const auto& segment : route.segments()) {
        w.writeStartElement(QStringLiteral("Segment"));
        const auto waypoints = route.getEquallySpacedWaypoints(segment->firstWaypoint()->time(), segment->lastWaypoint()->time(),
                                                               settings_->samplingInterval(), settings_->zeroTime());
        OptPL initialGuess = ParameterizedLocation(segmentIndex, 0.0);
        for (const auto& wp : waypoints) {
            w.writeStartElement(QStringLiteral("Sample"));
            const OptPL pl = route.getParameterizedLocationFromTime(wp->time(), initialGuess, ParameterizedLocation::Direction::Forward);
            const rp::RouteLocations locations(pl);
            for (const auto& t : types) {
                if (!t.selected) continue;
                const auto retriever = ExternalRoutePropertyRetriever(session_->settings()).delegate();
                const rp::RoutePropertyPtr p = rp::RoutePropertyTypes::create(t.routePropertyType, session_, locations, retriever);
                if (!p || !pl) continue;
                p->setCacheManager(cacheManager);
                if (p->containsValue()) w.writeAttribute(camelCase(t.routePropertyType), p->toString(&formatter));
            }
            w.writeEndElement();
            initialGuess = pl;
        }
        w.writeEndElement();
        segmentIndex++;
    }
    w.writeEndElement();
    w.writeEndDocument();
}

}  // namespace fr::exporters
