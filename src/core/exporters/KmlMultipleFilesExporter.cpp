#include "core/exporters/KmlMultipleFilesExporter.h"

#include "core/Document.h"
#include "core/LapCollection.h"
#include "core/LapType.h"
#include "core/Map.h"
#include "core/Route.h"
#include "core/RouteLineSettings.h"
#include "core/Session.h"
#include "core/SessionCollection.h"
#include "core/SessionSettings.h"
#include "core/exporters/KmlExporter.h"

namespace fr::exporters {

KmlMultipleFilesExporter::KmlMultipleFilesExporter(const QStringList& fileNames, const KmlMultipleFileExporterPropertiesPtr& mfp)
    : multipleFileExporterProperties_(mfp) {
    kmlProperties_ = std::make_shared<KmlProperties>();
    kmlProperties_->setMapType(KmlExportMapType::Map);
    kmlProperties_->setRouteType(mfp->includeRoutes() ? KmlExportRouteType::Monochrome : KmlExportRouteType::None);
    kmlProperties_->setReplayType(mfp->includeReplay() ? KmlExportReplayType::Monochrome : KmlExportReplayType::None);
    kmlProperties_->setReplayTimeInterval(mfp->replayTimeInterval());
    kmlProperties_->setReplayTails(mfp->replayTails());
    auto lineStyle = std::make_shared<KmlLineStyle>();
    lineStyle->setWidth(mfp->routeLineWidth());
    kmlProperties_->setRouteLineStyle(lineStyle);
    auto markerStyle = std::make_shared<KmlMarkerStyle>();
    markerStyle->setSize(3.0 * mfp->routeLineWidth());
    kmlProperties_->setReplayMarkerStyle(markerStyle);

    DateTime dateTime = DateTime::maxValue();
    bool sameSize = true;
    sessions_ = std::make_shared<SessionCollection>();
    for (const QString& fileName : fileNames) {
        DocumentPtr document;
        try {
            document = Document::open(fileName);
        } catch (const std::exception&) {
            document = nullptr;  // FastRoute: unreadable files are treated as invalid
        }
        if (document) {
            if (!document_) document_ = document;
            if (document->map()->image().size() != document_->map()->image().size()) sameSize = false;
            const SessionPtr session = (*document->sessions())[0];
            if (mfp->includeReplay() && session->route()->firstWaypoint()->time() < dateTime) dateTime = session->route()->firstWaypoint()->time();
            sessions_->add(session);
        } else {
            invalidFileNames_.append(fileName);
        }
    }
    kmlProperties_->setRouteAdaptionStyle(!sameSize ? KmlRouteAdaptationStyle::AdaptToSessionMapImage : KmlRouteAdaptationStyle::AdaptToDocumentMapImage);
    if (!mfp->includeReplay() || !mfp->massStart()) return;
    for (const SessionPtr& s : *sessions_) s->addTimeOffset(dateTime.subtract(s->route()->firstWaypoint()->time()));
    if (!mfp->replayRestartAfterEachLap()) return;
    const std::vector<TimeSpan> maxLapTimeDurations = getMaxLapTimeDurations(*sessions_);
    for (const SessionPtr& s : *sessions_) {
        LapPtr previous;
        std::vector<TimeSpan> list;
        for (const LapPtr& lap : *s->laps()) {
            if (previous && (lap->lapType() == LapType::Lap || lap->lapType() == LapType::Stop)) list.push_back(lap->time() - previous->time());
            previous = lap;
        }
        previous = nullptr;
        size_t num = 0;
        // Iterate over a snapshot: InsertIdleTime moves the lap times.
        const std::vector<LapPtr> laps = s->laps()->toVector();
        for (const LapPtr& lap : laps) {
            if (previous && (lap->lapType() == LapType::Lap || lap->lapType() == LapType::Stop)) {
                if (list[num] < maxLapTimeDurations[num]) s->insertIdleTime(lap->time(), maxLapTimeDurations[num] - list[num]);
                num++;
            }
            previous = lap;
        }
    }
}

void KmlMultipleFilesExporter::setRouteLineSettingsForSession(const SessionPtr& session, const QColor& color) {
    const RouteLineSettingsPtr rls = session->settings()->routeLineSettingsCollection().at(WaypointAttribute::Pace);
    rls->setMonochromeWidth(kmlProperties_->routeLineStyle()->width());
    rls->setMonochromeColor(color);
}

void KmlMultipleFilesExporter::exportKmz(QIODevice* stream) {
    auto imageExporter = std::make_shared<ImageExporter>(document_);
    imageExporter->setProperties(std::make_shared<ImageExporterProperties>());
    KmlExporter kmlExporter(document_, imageExporter, sessions_, stream);
    kmlExporter.setKmlProperties(kmlProperties_);
    const auto& colors = multipleFileExporterProperties_->colors();
    int num = 0;
    for (const SessionPtr& s : *sessions_) {
        auto ls = std::make_shared<KmlLineStyle>();
        ls->setColor(colors[static_cast<size_t>(num) % colors.size()]);
        ls->setWidth(kmlProperties_->routeLineStyle()->width());
        kmlExporter.routeLineStyleForSessions()[s.get()] = ls;
        if (multipleFileExporterProperties_->includeReplay()) {
            auto ms = std::make_shared<KmlMarkerStyle>();
            ms->setColor(colors[static_cast<size_t>(num) % colors.size()]);
            ms->setSize(kmlProperties_->replayMarkerStyle()->size());
            kmlExporter.replayMarkerStyleForSessions()[s.get()] = ms;
        }
        num++;
    }
    kmlExporter.exportKmz();
}

std::vector<TimeSpan> KmlMultipleFilesExporter::getMaxLapTimeDurations(const SessionCollection& sessions) {
    std::vector<TimeSpan> list;
    for (const SessionPtr& s : sessions) {
        size_t num = 0;
        LapPtr previous;
        for (const LapPtr& lap : *s->laps()) {
            if (previous && (lap->lapType() == LapType::Lap || lap->lapType() == LapType::Stop)) {
                const TimeSpan t = lap->time() - previous->time();
                if (list.size() <= num) list.push_back(t);
                else if (list[num] < t) list[num] = t;
                num++;
            }
            previous = lap;
        }
    }
    return list;
}

}  // namespace fr::exporters
