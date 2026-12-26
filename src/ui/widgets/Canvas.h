// Port of QuickRoute.Controls.Canvas (the map + route view with the route adjustment mouse tools).
//
// FastRoute: rendering keeps the original back buffer design (the zoomed map image and a map+routes
// image of the zoomed map size, so panning is a plain blit; see MapDrag for moving with the mouse), but the markers (handles, laps, hover
// marker) are painted on top of the visible part at paint time instead of copying the whole
// map+routes image into a third buffer on every mouse move.
#pragma once

#include <QCursor>
#include <QImage>
#include <QPoint>
#include <QRect>
#include <QWidget>
#include <algorithm>
#include <cmath>
#include <optional>

#include "core/Document.h"
#include "core/Foundation.h"
#include "core/Fwd.h"
#include "core/SessionCollection.h"

class QScrollBar;
class QMouseEvent;

namespace fr::ui {

class MapDrag;

class Canvas : public QWidget {
    Q_OBJECT
public:
    // [Flags] MapDrawingFlags
    enum MapDrawingFlags { Route = 1, Markers = 2 };
    enum class MouseTool { Pointer, AdjustRoute, ZoomIn, ZoomOut, Cut, Lap, MoveMap };
    enum class SessionDrawingMode { Selected, Current, None, All };

    explicit Canvas(QWidget* parent = nullptr);
    ~Canvas() override;

    const DocumentPtr& document() const { return document_; }
    void setDocument(const DocumentPtr& v);

    const SessionPtr& currentSession() const { return currentSession_; }
    void setCurrentSession(const SessionPtr& v);

    double zoom() const { return zoom_; }
    // The place of the map at `anchor` (a position on the panel) stays there; without it, the middle of the view does.
    void setZoom(double v, std::optional<QPointF> anchor = std::nullopt);
    // Zooms so that the whole map fits in the visible area (limited by min/max zoom).
    void zoomToFit(double maxZoom = 1e9);  // FastRoute: whole map in view, at most maxZoom
    double minZoom() const { return minZoom_; }
    void setMinZoom(double v) { minZoom_ = v; }
    double maxZoom() const { return maxZoom_; }
    void setMaxZoom(double v) { maxZoom_ = v; }

    const RouteLineSettingsPtr& routeLineSettings() const { return routeLineSettings_; }
    void setRouteLineSettings(const RouteLineSettingsPtr& v) { routeLineSettings_ = v; }

    MouseTool currentMouseTool() const { return currentMouseTool_; }
    void setCurrentMouseTool(MouseTool v);

    WaypointAttribute colorCodingAttribute() const { return colorCodingAttribute_; }
    void setColorCodingAttribute(WaypointAttribute v);
    std::optional<WaypointAttribute> secondaryColorCodingAttribute() const { return secondaryColorCodingAttribute_; }
    void setSecondaryColorCodingAttribute(std::optional<WaypointAttribute> v);

    bool preventRedraw() const { return preventRedraw_; }
    void setPreventRedraw(bool v) { preventRedraw_ = v; }

    Document::RouteDrawingMode routeDrawingMode() const { return routeDrawingMode_; }
    void setRouteDrawingMode(Document::RouteDrawingMode v) { routeDrawingMode_ = v; }

    SessionCollection& selectedSessions() { return selectedSessions_; }
    const SessionCollection& selectedSessions() const { return selectedSessions_; }
    void setSelectedSessions(const SessionCollection& v) { selectedSessions_ = v; }

    SessionDrawingMode sessionsToDraw() const { return sessionsToDraw_; }
    void setSessionsToDraw(SessionDrawingMode v) { sessionsToDraw_ = v; }

    void init();
    void drawMap(int flags);
    void alphaAdjustLap(const SessionPtr& session, const LapPtr& lap, double lapAlphaAdjustment, double courseAlphaAdjustment,
                        double defaultAlphaAdjustment);
    void drawActiveHandle(const OptPL& pl);
    void centerMap(const PointD& p);
    void ensureLegIsVisible(const RectangleD& rect, bool allowZoomChange);
    void ensureLegIsVisible(const PointD& p0, const PointD& p1);
    void addLap(const ParameterizedLocation& parameterizedLocation, bool showLapTimeForm);
    void deleteLap(const LapPtr& lap);
    void cut(const ParameterizedLocation& parameterizedLocation);
    void cut(const ParameterizedLocation& parameterizedLocation, std::optional<DateTime> time);

    static QCursor getCursor(MouseTool mouseTool);

    // FastRoute: the widget the map is drawn on (the original canvasPanel); for tests / cursor queries.
    QWidget* canvasPanel() const { return canvasPanel_; }
    // FastRoute: canvas panel coordinates of a map image location (original-size pixels); for tests.
    QPoint mapToPanel(const PointD& mapLocation) const;

signals:
    void documentChanged();
    void beforeZoomChanged();
    void afterZoomChanged();
    void routeMouseHover(fr::ParameterizedLocation parameterizedLocation, bool isClose);
    void currentSessionChanged();
    void actionPerformed(fr::actions::IActionPtr action);
    void mouseLeave();

protected:
    void resizeEvent(QResizeEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    struct MouseArgs {
        QPoint location;
        Qt::MouseButton button = Qt::NoButton;
        QPointF position = location;  // not rounded
        int x() const { return location.x(); }
        int y() const { return location.y(); }
    };
    struct MouseInfo {
        std::optional<MouseArgs> mouseDownArgs, mouseMoveArgs, mouseUpArgs;
        void reset() { mouseDownArgs.reset(); mouseMoveArgs.reset(); mouseUpArgs.reset(); }
    };

    static constexpr double LAP_CLOSENESS_TOLERANCE = 16.0;
    static constexpr double ROUTE_CLOSENESS_TOLERANCE = 32.0;
    static constexpr double MIN_SCREEN_CLOSENESS = 12.0;

    void paintPanel(QPainter& p, const QRect& clip);
    void updateBackBuffer();
    void beginMoveMapWithMouse();
    void endMoveMapWithMouse();
    void checkMouseHovering();
    void resetMouseHoverHandle();
    HandlePtr getClosestHandle(const PointD& location, double& distance) const;
    LapPtr getClosestLap(const PointD& location, double& distance) const;
    void createAdjustedRoutes();
    void drawRoutes(QImage& target, const QImage& mapImage, Document::RouteDrawingMode mode, const SessionSettingsPtr& sessionSettings);
    std::vector<SessionPtr> getSessions(SessionDrawingMode mode) const;
    void drawMarkers(QPainter& g) const;
    void drawHandle(QPainter& g, const HandlePtr& handle) const;
    // FastRoute: scales of the markers and of the route line. When the map is zoomed out, they get smaller more slowly than it.
    double markerZoom() const { return zoom_ < 1.0 ? std::pow(zoom_, 0.35) : zoom_; }
    double lineZoom() const { return zoom_ < 1.0 ? std::sqrt(zoom_) : zoom_; }
    // FastRoute: a tolerance in map pixels that is not smaller than a marker on the screen.
    double closeness(double tolerance) const { return std::max(tolerance, MIN_SCREEN_CLOSENESS / zoom_); }
    void resizeCanvas();
    void updateScrollbarProperties();
    void layoutChildren();
    RectangleD getViewport() const;
    void createBackBuffer();
    void executeAction(const actions::IActionPtr& action);
    void deleteActiveHandle();
    void beginActiveHandleMoving();
    void endActiveHandleMoving();
    void endActiveLapMoving();
    // The mouse cursor on the panel, if it is there.
    std::optional<QPointF> cursorOnPanel() const;
    void zoomIn();
    void zoomOut();
    QSize canvasSize() const;
    void computeOrigo();
    void setScrX(double v);
    void setScrY(double v);
    void setView(const QPointF& view);
    int scrXMax() const { return scrXMaximum_ - scrXLargeChange_; }
    int scrYMax() const { return scrYMaximum_ - scrYLargeChange_; }

    void panelMouseDown(QMouseEvent* e);
    void panelMouseMove(QMouseEvent* e);
    void panelMouseUp(QMouseEvent* e);
    void panelMouseWheel(QWheelEvent* e);
    IMarkerDrawerPtr markerDrawer(MarkerType type) const;

    QWidget* canvasPanel_ = nullptr;
    QScrollBar* scrX_ = nullptr;
    QScrollBar* scrY_ = nullptr;
    QWidget* bottomRightPanel_ = nullptr;
    bool scrXVisible_ = false;
    bool scrYVisible_ = false;
    int scrXMaximum_ = 100, scrXLargeChange_ = 10, scrYMaximum_ = 100, scrYLargeChange_ = 10;

    MouseInfo mouseInfo_;
    Qt::KeyboardModifiers modifiers_ = Qt::NoModifier;
    HandlePtr activeHandle_;
    PointD activeHandleOffset_;
    PointD activeHandleOldLocation_;
    LapPtr activeLap_;
    WaypointAttribute colorCodingAttribute_ = WaypointAttribute::Pace;
    std::optional<WaypointAttribute> secondaryColorCodingAttribute_;
    MouseTool currentMouseTool_ = MouseTool::Pointer;
    SessionPtr currentSession_;
    DocumentPtr document_;
    size_t mapChangedToken_ = 0;
    bool initialized_ = false;
    bool isNewHandle_ = false;
    double maxZoom_ = 2.0;
    double minZoom_ = 0.25;
    HandlePtr mouseHoverHandle_;
    bool movingActiveHandleNow_ = false;
    bool movingActiveLapNow_ = false;
    LapPtr oldActiveLap_;
    QPoint origo_;
    // FastRoute: upper left corner of the visible part of the zoomed map. The scroll bars show it rounded.
    QPointF view_;
    MapDrag* drag_ = nullptr;
    bool preventRedraw_ = false;
    bool preventScrollEvents_ = false;
    Document::RouteDrawingMode routeDrawingMode_ = Document::RouteDrawingMode::Extended;
    QImage routeImage_;  // zoomed map + routes
    RouteLineSettingsPtr routeLineSettings_;
    SessionCollection selectedSessions_;
    double zoom_ = 1.0;
    QImage zoomedMapImage_;
    SessionDrawingMode sessionsToDraw_ = SessionDrawingMode::Selected;
    std::optional<QRect> rubberBand_;  // ZoomIn tool rectangle (panel coordinates)
};

}  // namespace fr::ui
