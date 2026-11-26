// Port of QuickRoute.BusinessEntities.Exporters.KmlExporter: exports documents as KMZ (doc.kml + map ground
// overlay image + style icons), with optional monochrome / color coded route lines and replay (time-stamped
// markers and tails).
//
// FastRoute: the KMZ is assembled in memory with miniz (FR_HAVE_MINIZ); the original wrote the parts to a temp
// folder first. exportKmz() throws fr::Exception when built without miniz.
#pragma once

#include "core/Fwd.h"
#include "core/exporters/KmlExportDocument.h"
#include "core/exporters/KmlGroundOverlay.h"
#include "core/exporters/KmlProperties.h"

#include <QByteArray>
#include <QImage>
#include <QSize>
#include <QStringList>

#include <map>
#include <utility>
#include <vector>

class QIODevice;
class QXmlStreamWriter;

namespace fr::exporters {

class KmlExporter {
public:
    KmlExporter(const DocumentPtr& document, const ImageExporterPtr& imageExporter, QIODevice* outputStream);
    KmlExporter(const DocumentPtr& document, const ImageExporterPtr& imageExporter, const SessionCollectionPtr& sessions, QIODevice* outputStream);
    KmlExporter(const QStringList& documentFileNames, const ImageExporterPropertiesPtr& imageExporterProperties, QIODevice* outputStream);

    QIODevice* outputStream() const { return outputStream_; }
    const KmlPropertiesPtr& kmlProperties() const { return kmlProperties_; }
    void setKmlProperties(const KmlPropertiesPtr& v) { kmlProperties_ = v; }
    // Keyed by session identity.
    std::map<const Session*, KmlLineStylePtr>& routeLineStyleForSessions() { return routeLineStyleForSessions_; }
    std::map<const Session*, KmlMarkerStylePtr>& replayMarkerStyleForSessions() { return replayMarkerStyleForSessions_; }
    int noOfColorCodedSteps() const { return noOfColorCodedSteps_; }
    void setNoOfColorCodedSteps(int v) { noOfColorCodedSteps_ = v; }

    // tempBasePath is unused (FastRoute builds the KMZ in memory); kept for API compatibility.
    void exportKmz(const QString& tempBasePath = QString());

private:
    KmlExporter();
    void createKml(QXmlStreamWriter& writer);
    static void createFolderElement(const QString& name, bool openChildren, QXmlStreamWriter& writer);
    static void createDocumentElement(const QString& name, bool openChildren, QXmlStreamWriter& writer);
    void createStyles(QXmlStreamWriter& writer);
    void createGeneralStyles(QXmlStreamWriter& writer);
    void createIconStyles(QXmlStreamWriter& writer);
    void createRouteLineStyles(QXmlStreamWriter& writer);
    void createMonochromeRouteLineStyles();
    void createColorCodedRouteLineStyles();
    void createReplayStyles(QXmlStreamWriter& writer);
    void createMonochromeReplayStyles();
    void createColorCodedReplayStyles();
    KmlLineStylePtr getLineStyleFromWaypoint(const Waypoint& waypoint, const ImageExporter& imageExporter, const SessionSettings& sessionSettings) const;
    KmlMarkerStylePtr getMarkerStyleFromWaypoint(const Waypoint& waypoint, const ImageExporter& imageExporter, const SessionSettings& sessionSettings) const;
    KmlLineStylePtr getRouteLineStyleForSession(const SessionPtr& s) const;
    KmlMarkerStylePtr getReplayMarkerStyleForSession(const SessionPtr& s) const;
    QString getLineStyleId(const KmlLineStylePtr& style);
    QString getMarkerStyleId(const KmlMarkerStylePtr& style);
    RoutePtr getRouteForSession(const SessionPtr& session, KmlExportDocument* parentDocument);
    void createGroundOverlay(KmlExportDocument& kmlExportDocument, int documentCount, QXmlStreamWriter& writer);
    QString getGroundOverlayUrl(KmlExportDocument& kmlExportDocument);
    void createRouteLines(const SessionPtr& session, KmlExportDocument& parentDocument, int sessionCount, QXmlStreamWriter& writer);
    void createMonochromeRouteLines(const SessionPtr& session, KmlExportDocument& parentDocument, QXmlStreamWriter& writer);
    void createColorCodedRouteLines(const SessionPtr& session, KmlExportDocument& parentDocument, QXmlStreamWriter& writer);
    void createLineStringPlacemark(const std::vector<WaypointPtr>& waypoints, const KmlLineStylePtr& routeLineStyle,
                                   const std::optional<DateTime>& appearTime, const std::optional<DateTime>& disappearTime, QXmlStreamWriter& writer);
    void createReplay(const SessionPtr& session, KmlExportDocument& parentDocument, int sessionCount, QXmlStreamWriter& writer);
    void createReplayMarkers(const SessionPtr& session, KmlExportDocument& parentDocument, QXmlStreamWriter& writer);
    void createReplayTails(const SessionPtr& session, KmlExportDocument& parentDocument, const KmlReplayTail& templateTail, QXmlStreamWriter& writer);
    void createReplayPlacemark(const Waypoint& waypoint, const KmlMarkerStylePtr& style, const std::optional<DateTime>& appearTime,
                               const std::optional<DateTime>& disappearTime, QXmlStreamWriter& writer);
    void createIconStyle(const QImage& bitmap, const QString& styleId, bool showChildren, QXmlStreamWriter& writer);
    void saveBitmapToKmz(const QImage& bitmap, const QString& path, const QString& fileName);
    void addFileToKmz(const QString& pathInArchive, const QByteArray& data);

    static QImage createMapThumbnail(const QImage& original, const QSize& thumbnailSize);
    static QImage createRouteThumbnail(const Route& route, const QSize& thumbnailSize, const QColor& routeLineColor, double routeLineWidth);
    static QImage createReplayThumbnail(const QColor& color, const QSize& thumbnailSize);
    static QImage createReplayMarkerThumbnail(const QColor& color, const QSize& markerSize, const QSize& thumbnailSize);
    static QImage createReplayTailThumbnail(const QSize& thumbnailSize, const QColor& lineColor, double lineWidth);
    static std::optional<std::vector<LongLat>> getOrthogonallyRotatedCorners(KmlExportDocument& kmlExportDocument);
    static double getImageRotationD(KmlExportDocument& kmlExportDocument);
    static QString formatTime(const DateTime& time);

    static constexpr double replayMarkerSizeFactor = 3.0;
    std::vector<KmlExportDocumentPtr> kmlExportDocuments_;
    QIODevice* outputStream_ = nullptr;
    int iconStyleCount_ = 0;
    // Insertion-ordered dictionaries with value-equality keys (like the C# Dictionary<KmlLineStyle, string>).
    std::vector<std::pair<KmlLineStyle, QString>> routeLineStyles_;
    std::vector<std::pair<KmlMarkerStyle, QString>> markerStyles_;
    std::map<const Session*, RoutePtr> adaptedRoutes_;
    KmlPropertiesPtr kmlProperties_;
    std::map<const KmlExportDocument*, KmlGroundOverlayPtr> groundOverlays_;
    std::map<QString, QByteArray> overlayFiles_;  // FastRoute: in-memory "temp files" (href -> bytes)
    std::map<const Session*, KmlLineStylePtr> routeLineStyleForSessions_;
    std::map<const Session*, KmlMarkerStylePtr> replayMarkerStyleForSessions_;
    int noOfColorCodedSteps_ = 32;
    std::vector<std::pair<QString, QByteArray>> kmzEntries_;  // in archive order; directories end with '/'
};

}  // namespace fr::exporters
