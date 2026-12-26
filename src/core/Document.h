// Port of QuickRoute.BusinessEntities.Document (map + sessions + settings; the QuickRoute document).
#pragma once

#include "core/Event.h"
#include "core/Foundation.h"
#include "core/Fwd.h"
#include "core/GeneralMatrix.h"
#include "core/QuickRouteFileFormat.h"

#include <QImage>
#include <QRect>
#include <QSize>
#include <QString>

#include <optional>
#include <vector>

class QPainter;

namespace fr {

class Document {
public:
    enum class RouteDrawingMode : int { Simple = 0, Extended, None };

    // For deserializers: an empty document (set the fields through the setters / *Raw setters).
    Document();
    Document(const MapPtr& map, const DocumentSettingsPtr& settings);
    Document(const MapPtr& map, const RoutePtr& route, const LapCollectionPtr& laps, const DocumentSettingsPtr& settings);
    // initialTransformationMatrix.isNull() = C# null.
    Document(const MapPtr& map, const RoutePtr& route, const LapCollectionPtr& laps, const GeneralMatrix& initialTransformationMatrix,
             const DocumentSettingsPtr& settings);
    Document(const MapPtr& map, const RoutePtr& route, const LapCollectionPtr& laps, const GeneralMatrix& initialTransformationMatrix,
             const std::optional<LongLat>& projectionOrigin, const DocumentSettingsPtr& settings);

    const MapPtr& map() const { return map_; }
    void setMap(const MapPtr& v);  // raises mapChanged
    // FastRoute: whether the adjustment of the routes can be kept on this map, i.e. it has the same shape as the current one.
    bool fitsAdjustment(const Map& map) const;
    // FastRoute: another image of the map. The routes keep their adjustment (scaled) if it fits, otherwise they start
    // over from `transformation` (of a georeferenced map; may be null).
    void replaceMap(const MapPtr& map, const TransformationPtr& transformation);
    // FastRoute: another route in place of the session's, placed on the map like the old one was if it is in the same
    // area. Returns the new session, which has the settings and the person of the old one.
    SessionPtr replaceRoute(const SessionPtr& session, const RoutePtr& route, const LapCollectionPtr& laps);
    const DocumentSettingsPtr& settings() const { return settings_; }
    // Also gives every session a copy of the default session settings (like the original).
    void setSettings(const DocumentSettingsPtr& v);
    const SessionCollectionPtr& sessions() const { return sessions_; }
    void setSessions(const SessionCollectionPtr& v) { sessions_ = v; }
    // nullopt = C# null (only documents opened from QuickRoute JPEG files / set by the UI have one).
    const std::optional<LongLat>& projectionOrigin() const { return projectionOrigin_; }
    void setProjectionOrigin(const std::optional<LongLat>& v) { projectionOrigin_ = v; }
    const QString& fileName() const { return fileName_; }  // null QString = C# null
    void setFileName(const QString& v) { fileName_ = v; }
    // Returns a generated DocumentProperties object (name from the file name or the route start time) if none is set.
    DocumentPropertiesPtr properties() const;
    void setProperties(const DocumentPropertiesPtr& v) { properties_ = v; }
    // FastRoute: the stored properties (nullptr if none), for serializers.
    const DocumentPropertiesPtr& propertiesRaw() const { return properties_; }
    void setSettingsRaw(const DocumentSettingsPtr& v) { settings_ = v; }
    QuickRouteFileFormat fileFormat() const { return fileFormat_; }
    void setFileFormat(QuickRouteFileFormat v) { fileFormat_ = v; }

    Event<> mapChanged;

    void save(const QString& fileName);  // .qrt (through fr::io::saveQrt)
    void initialize();

    QImage createMapImage(double zoom) const;
    void drawRoutes(const std::vector<SessionPtr>& sessionsToDraw, double zoom, QPainter& painter, const QImage& mapImage, RouteDrawingMode mode,
                    WaypointAttribute colorCodingAttribute, std::optional<WaypointAttribute> secondaryColorCodingAttribute,
                    const SessionSettingsPtr& sessionSettings, std::optional<double> lineZoom = std::nullopt) const;
    QSize calculateImageForExportSize(double zoomValue) const;
    QImage createMapAndRouteImage(bool showMap, double zoomValue, const SessionCollection& sessionsToDraw, WaypointAttribute colorCodingAttribute,
                                  std::optional<WaypointAttribute> secondaryColorCodingAttribute, RouteDrawingMode mode,
                                  const SessionSettingsPtr& sessionSettings) const;
    QImage createMapAndRouteImage(bool showRouteLine, double zoomValue, const SessionPtr& sessionToDraw, const std::vector<int>& legsToDraw,
                                  double frameWidth, WaypointAttribute colorCodingAttribute,
                                  std::optional<WaypointAttribute> secondaryColorCodingAttribute, RouteDrawingMode mode,
                                  const SessionSettingsPtr& sessionSettings) const;
    std::vector<LongLat> getImageCornersLongLat(const QRect& imageBounds, const QRect& mapBounds, double zoomValue) const;
    std::vector<LongLat> getMapCornersLongLat() const;
    LongLat getLongLatForMapImagePosition(const PointD& mapImagePosition, const GeneralMatrix& averageTransformationMatrixInverse) const;

    static QString getVersionString();
    static DocumentPtr open(const QString& fileName);
    // Returns nullptr for unknown file formats.
    static DocumentPtr open(const QString& fileName, const DocumentSettingsPtr& defaultSettings);
    static QuickRouteFileFormat getFileFormat(const QString& fileName);
    static DocumentPtr openFromQrt(const QString& fileName);
    static DocumentPtr openFromXml(const QString& fileName, const DocumentSettingsPtr& settings);
    // nullptr if the file is not a QuickRoute JPEG file.
    static DocumentPtr openFromJpeg(const QString& fileName, const DocumentSettingsPtr& settings);

    // Brings documents created by older QuickRoute versions up to date (public for the file format readers).
    static void updateDocumentToCurrentVersion(Document& doc);

private:
    static void adjustFrameToImage(RectangleD& frame, const QImage& image);
    static RectangleD getFrame(double zoomValue, const Session& sessionToDraw, const std::vector<int>& legsToDraw, double frameWidth,
                               WaypointAttribute colorCodingAttribute, RouteDrawingMode mode);
    QSize getMapImageSize(double zoomValue) const;

    static constexpr int exportImageHeaderHeight = 64;
    static constexpr int exportImageBorderWidth = 1;

    MapPtr map_;
    DocumentSettingsPtr settings_;
    SessionCollectionPtr sessions_;
    std::optional<LongLat> projectionOrigin_;
    DocumentPropertiesPtr properties_;
    QString fileName_;
    QuickRouteFileFormat fileFormat_ = QuickRouteFileFormat::Qrt;
};

}  // namespace fr
