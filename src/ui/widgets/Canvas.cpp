// Port of QuickRoute.Controls.Canvas.
#include "ui/widgets/Canvas.h"

#include <QApplication>
#include <QCursor>
#include <QFile>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QScrollBar>
#include <QStyle>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>
#include <map>

#include "core/AdjustedRoute.h"
#include "core/AlphaAdjustmentChange.h"
#include "core/CutType.h"
#include "core/GeneralMatrix.h"
#include "core/Handle.h"
#include "core/IMarkerDrawer.h"
#include "core/Lap.h"
#include "core/LapCollection.h"
#include "core/LapType.h"
#include "core/LinearAlgebraUtil.h"
#include "core/Map.h"
#include "core/MarkerType.h"
#include "core/Route.h"
#include "core/Session.h"
#include "core/SessionSettings.h"
#include "core/Waypoint.h"
#include "core/actions/AddHandleAction.h"
#include "core/actions/AddLapAction.h"
#include "core/actions/CutRouteAction.h"
#include "core/actions/DeleteHandleAction.h"
#include "core/actions/DeleteLapAction.h"
#include "core/actions/EditLapAction.h"
#include "core/actions/MoveHandleAction.h"
#include "ui/dialogs/LapTimeForm.h"
#include "ui/dialogs/RouteCutForm.h"

namespace fr::ui {

namespace {
// The workspace around the map image (FastRoute light theme; QuickRoute used SystemColors.AppWorkspace).
const QColor kAppWorkspace(0xE9, 0xEB, 0xEE);
}  // namespace

Canvas::Canvas(QWidget* parent) : QWidget(parent) {
    canvasPanel_ = new QWidget(this);
    canvasPanel_->setObjectName("canvasPanel");
    canvasPanel_->setAttribute(Qt::WA_OpaquePaintEvent);
    canvasPanel_->setMouseTracking(true);
    canvasPanel_->setFocusPolicy(Qt::StrongFocus);
    canvasPanel_->installEventFilter(this);
    scrX_ = new QScrollBar(Qt::Horizontal, this);
    scrY_ = new QScrollBar(Qt::Vertical, this);
    scrX_->setSingleStep(10);
    scrY_->setSingleStep(10);
    bottomRightPanel_ = new QWidget(this);
    bottomRightPanel_->setAutoFillBackground(true);
    scrX_->hide();
    scrY_->hide();
    bottomRightPanel_->hide();
    auto onScroll = [this](int) {
        // Scrollbar_ValueChanged / Scrollbar_Scroll -> UpdateBackBuffer
        canvasPanel_->update();
    };
    connect(scrX_, &QScrollBar::valueChanged, this, onScroll);
    connect(scrY_, &QScrollBar::valueChanged, this, onScroll);
    setFocusPolicy(Qt::StrongFocus);
    resize(361, 216);
}

Canvas::~Canvas() {
    if (document_ && mapChangedToken_) document_->mapChanged.disconnect(mapChangedToken_);
}

// ---------------------------------------------------------------------------------------------
// Properties

void Canvas::setDocument(const DocumentPtr& v) {
    if (!v || v != document_) {
        // FastRoute: unsubscribe from the previous document (the original leaked the handler).
        if (document_ && mapChangedToken_) document_->mapChanged.disconnect(mapChangedToken_);
        mapChangedToken_ = 0;
        document_ = v;
        if (document_) {
            // FastRoute: the current session must belong to the new document.
            if (currentSession_ && !document_->sessions()->contains(currentSession_)) currentSession_.reset();
            activeHandle_.reset();
            mouseHoverHandle_.reset();
            activeLap_.reset();
            createBackBuffer();
            init();
            mapChangedToken_ = document_->mapChanged.connect([this] { createBackBuffer(); });
        } else {
            currentSession_.reset();
            zoomedMapImage_ = QImage();
            routeImage_ = QImage();
            initialized_ = false;
            canvasPanel_->update();
        }
        emit documentChanged();
    }
}

void Canvas::setCurrentSession(const SessionPtr& v) {
    if (document_ && v != currentSession_) {
        if (!document_->sessions()->contains(v)) throw Exception("The session does not exist in the session collection.");
        // FastRoute: reset the marker state belonging to the previous session.
        if (activeHandle_ && currentSession_) activeHandle_->setMarkerDrawer(markerDrawer(MarkerType::Handle));
        activeHandle_.reset();
        mouseHoverHandle_.reset();
        activeLap_.reset();
        currentSession_ = v;
        emit currentSessionChanged();
    }
}

void Canvas::setZoom(double value) {
    value = std::min(std::max(value, minZoom_), maxZoom_);
    if (value != zoom_) {
        emit beforeZoomChanged();
        const double oldZoom = zoom_;
        zoom_ = value;
        if (initialized_ && !zoomedMapImage_.isNull()) {
            const PointD p((scrX_->value() + std::min(zoomedMapImage_.width(), canvasPanel_->width()) / 2.0) / oldZoom,
                           (scrY_->value() + std::min(zoomedMapImage_.height(), canvasPanel_->height()) / 2.0) / oldZoom);
            createBackBuffer();
            preventScrollEvents_ = true;
            updateScrollbarProperties();
            centerMap(p);
            preventScrollEvents_ = false;
            drawMap(Route | Markers);
        }
        emit afterZoomChanged();
    }
}

void Canvas::setCurrentMouseTool(MouseTool value) {
    const Document::RouteDrawingMode oldMode = routeDrawingMode_;
    currentMouseTool_ = value;
    canvasPanel_->setCursor(getCursor(currentMouseTool_));
    routeDrawingMode_ = currentMouseTool_ != MouseTool::AdjustRoute ? Document::RouteDrawingMode::Extended : Document::RouteDrawingMode::Simple;
    int flags = Markers;
    if (routeDrawingMode_ != oldMode) flags |= Route;
    drawMap(flags);
}

void Canvas::setColorCodingAttribute(WaypointAttribute v) {
    colorCodingAttribute_ = v;
    drawMap(Route | Markers);
}

void Canvas::setSecondaryColorCodingAttribute(std::optional<WaypointAttribute> v) {
    secondaryColorCodingAttribute_ = v;
    drawMap(Route | Markers);
}

QSize Canvas::canvasSize() const { return canvasPanel_->size(); }

QPoint Canvas::mapToPanel(const PointD& mapLocation) const {
    return QPoint(static_cast<int>(std::lround(zoom_ * mapLocation.x)) - scrX_->value() + origo_.x(),
                  static_cast<int>(std::lround(zoom_ * mapLocation.y)) - scrY_->value() + origo_.y());
}

IMarkerDrawerPtr Canvas::markerDrawer(MarkerType type) const {
    if (!currentSession_ || !currentSession_->settings()) return nullptr;
    const auto& drawers = currentSession_->settings()->markerDrawers();
    const auto it = drawers.find(type);
    return it == drawers.end() ? nullptr : it->second;
}

// ---------------------------------------------------------------------------------------------
// Drawing

void Canvas::init() {
    initialized_ = true;
    preventScrollEvents_ = true;
    scrX_->setValue(scrX_->minimum());
    scrY_->setValue(scrY_->minimum());
    preventScrollEvents_ = false;
    if (document_->sessions() && document_->sessions()->count() > 0)
        document_->setProjectionOrigin((*document_->sessions())[0]->projectionOrigin());
    createAdjustedRoutes();
    drawMap(Route | Markers);
    resizeCanvas();
}

void Canvas::drawMap(int flags) {
    if (preventRedraw_ || !document_ || !document_->map()) return;
    if ((flags & Route) == Route) {
        Document::RouteDrawingMode mode = routeDrawingMode_;
        if (selectedSessions_.count() > 1) mode = Document::RouteDrawingMode::Simple;
        drawRoutes(routeImage_, zoomedMapImage_, mode, nullptr);
    }
    // Markers are painted on top of the route image in the paint event.
    updateBackBuffer();
}

void Canvas::alphaAdjustLap(const SessionPtr& session, const LapPtr& lap, double lapAlphaAdjustment, double courseAlphaAdjustment,
                            double defaultAlphaAdjustment) {
    const RoutePtr& route = session->route();
    int index = -1;
    if (lap && lap->lapType() != LapType::Start) {
        for (int i = 0; i < session->laps()->count(); i++) {
            if ((*session->laps())[i] == lap) {
                index = i;
                break;
            }
        }
    }
    const auto plFromTime = [&](const DateTime& t) { return route->getParameterizedLocationFromTime(t).value_or(route->firstPL()); };
    // FastRoute: index > 0 guard (the original would throw for a non-start lap at index 0).
    if (index > 0) {
        const LapPtr& previousLap = (*session->laps())[index - 1];
        std::vector<AlphaAdjustmentChangePtr> list;
        if (route->firstWaypoint()->time() < previousLap->time())
            list.push_back(std::make_shared<AlphaAdjustmentChange>(plFromTime(route->firstWaypoint()->time()), courseAlphaAdjustment));
        list.push_back(std::make_shared<AlphaAdjustmentChange>(plFromTime(previousLap->time()), lapAlphaAdjustment));
        list.push_back(std::make_shared<AlphaAdjustmentChange>(plFromTime(lap->time()), courseAlphaAdjustment));
        session->setAlphaAdjustmentChanges(list);
    } else {
        std::vector<AlphaAdjustmentChangePtr> list;
        list.push_back(std::make_shared<AlphaAdjustmentChange>(plFromTime(route->firstWaypoint()->time()), defaultAlphaAdjustment));
        session->setAlphaAdjustmentChanges(list);
    }
    drawMap(Route | Markers);
}

void Canvas::computeOrigo() {
    if (routeImage_.isNull()) {
        origo_ = QPoint(0, 0);
        return;
    }
    origo_ = QPoint(std::max(0, (canvasPanel_->width() - routeImage_.width()) / 2),
                    std::max(0, (canvasPanel_->height() - routeImage_.height()) / 2));
}

void Canvas::updateBackBuffer() {
    computeOrigo();
    canvasPanel_->update();
}

void Canvas::paintPanel(QPainter& g, const QRect& clip) {
    g.fillRect(clip, kAppWorkspace);
    if (routeImage_.isNull()) return;
    computeOrigo();
    const QSize size(std::min(canvasPanel_->width(), routeImage_.width()), std::min(canvasPanel_->height(), routeImage_.height()));
    const QRect destRect(origo_, size);
    const QRect srcRect(QPoint(scrX_->value(), scrY_->value()), size);
    g.drawImage(destRect, routeImage_, srcRect);
    g.setPen(Qt::black);
    g.drawRect(QRect(origo_.x() - 1, origo_.y() - 1, size.width() + 1, size.height() + 1));

    g.save();
    g.setClipRect(destRect);
    g.translate(origo_.x() - scrX_->value(), origo_.y() - scrY_->value());
    g.setRenderHint(QPainter::Antialiasing);
    drawMarkers(g);
    g.restore();

    if (rubberBand_) {
        QPen pen(Qt::black);
        pen.setStyle(Qt::DotLine);
        g.setPen(pen);
        g.setBrush(Qt::NoBrush);
        g.drawRect(*rubberBand_);
    }
}

void Canvas::moveMapWithMouse() {
    if (mouseInfo_.mouseDownArgs && mouseInfo_.mouseMoveArgs) {
        const int vx = mouseDownScrollbarValues_.x() + (mouseInfo_.mouseDownArgs->x() - mouseInfo_.mouseMoveArgs->x()) - origo_.x();
        const int vy = mouseDownScrollbarValues_.y() + (mouseInfo_.mouseDownArgs->y() - mouseInfo_.mouseMoveArgs->y()) - origo_.y();
        setScrX(std::max(0, std::min(std::max(vx, 0), scrXMax())));
        setScrY(std::max(0, std::min(std::max(vy, 0), scrYMax())));
        updateBackBuffer();
        // A mouse that reports often keeps the event queue busy and delays update(): paint at once, but leave time for
        // the movements in between.
        constexpr qint64 kPaintIntervalMs = 7;
        if (!lastMovePaint_.isValid() || lastMovePaint_.elapsed() >= kPaintIntervalMs) {
            canvasPanel_->repaint();
            lastMovePaint_.start();
        }
    }
}

void Canvas::beginMoveMapWithMouse() {
    movingMapWithMouseNow_ = true;
    previousMouseTool_ = currentMouseTool_;
    currentMouseTool_ = MouseTool::MoveMap;
    canvasPanel_->setCursor(getCursor(currentMouseTool_));
    preventScrollEvents_ = true;
    rememberScrollPosition();
}

void Canvas::rememberScrollPosition() {
    computeOrigo();
    // The original subtracts origo when moving; compensate so that the map does not jump when origo != 0.
    mouseDownScrollbarValues_ = QPoint(scrX_->value() + origo_.x(), scrY_->value() + origo_.y());
}

void Canvas::endMoveMapWithMouse() {
    currentMouseTool_ = previousMouseTool_;
    canvasPanel_->setCursor(getCursor(currentMouseTool_));
    movingMapWithMouseNow_ = false;
}

void Canvas::checkMouseHovering() {
    if (!currentSession_ || !currentSession_->adjustedRoute() || !mouseInfo_.mouseMoveArgs) return;
    const PointD mouseLocation = PointD(mouseInfo_.mouseMoveArgs->x() + scrX_->value() - origo_.x(),
                                        mouseInfo_.mouseMoveArgs->y() + scrY_->value() - origo_.y()) /
                                 zoom_;
    double distance = 0.0;
    const OptPL closestPL = currentSession_->adjustedRoute()->getClosestParameterizedLocation(mouseLocation, distance);
    if (!movingActiveHandleNow_ && !movingActiveLapNow_) {
        if (!closestPL) {
            if (mouseHoverHandle_) {
                resetMouseHoverHandle();
                drawMap(Markers);
            }
            return;
        }
        double handleDistance = 0.0;
        double lapDistance = 0.0;
        HandlePtr handle;
        LapPtr lap;
        const bool shift = (modifiers_ & Qt::ShiftModifier) != 0;
        const PointD location = currentSession_->adjustedRoute()->getLocationFromParameterizedLocation(closestPL).value_or(PointD());
        if (!shift && currentMouseTool_ == MouseTool::AdjustRoute) handle = getClosestHandle(location, handleDistance);
        if (!shift) lap = getClosestLap(location, lapDistance);

        if (distance >= ROUTE_CLOSENESS_TOLERANCE) {
            resetMouseHoverHandle();
            emit routeMouseHover(*closestPL, false);
        } else if (handle && handleDistance < ROUTE_CLOSENESS_TOLERANCE && (!lap || !(lapDistance * 1.00001 < handleDistance))) {
            if (activeHandle_) activeHandle_->setMarkerDrawer(markerDrawer(MarkerType::Handle));
            activeHandle_ = handle;
            activeHandleOldLocation_ = activeHandle_->location();
            activeHandleOffset_ = mouseLocation - activeHandle_->location();
            activeHandle_->setMarkerDrawer(markerDrawer(MarkerType::ActiveHandle));
            mouseHoverHandle_.reset();
            activeLap_.reset();
            emit routeMouseHover(activeHandle_->parameterizedLocation(), true);
        } else if (lap && lapDistance < LAP_CLOSENESS_TOLERANCE) {
            const OptPL lapPL = currentSession_->route()->getParameterizedLocationFromTime(lap->time());
            if (lapPL) {
                const PointD lapLocation = currentSession_->adjustedRoute()->getLocationFromParameterizedLocation(lapPL).value_or(PointD());
                const GeneralMatrix m = currentSession_->getTransformationMatrixFromParameterizedLocation(*lapPL);
                mouseHoverHandle_ = std::make_shared<Handle>(*lapPL, std::optional<DateTime>(lap->time()), lapLocation, m,
                                                             markerDrawer(MarkerType::MouseHover));
                emit routeMouseHover(*lapPL, true);
            }
            activeLap_ = lap;
        } else {
            if (activeHandle_) activeHandle_->setMarkerDrawer(markerDrawer(MarkerType::Handle));
            activeHandle_.reset();
            activeLap_.reset();
            const GeneralMatrix m = currentSession_->getTransformationMatrixFromParameterizedLocation(*closestPL);
            mouseHoverHandle_ = std::make_shared<Handle>(*closestPL, location, m, markerDrawer(MarkerType::MouseHover));
            emit routeMouseHover(*closestPL, true);
        }
        drawMap(Markers);
    } else if (movingActiveHandleNow_) {
        activeHandle_->setLocation(mouseLocation - activeHandleOffset_);
        currentSession_->updateHandle(activeHandle_);
        drawMap(Route | Markers);
    } else if (movingActiveLapNow_ && closestPL) {
        activeLap_->setTime(currentSession_->route()->getTimeFromParameterizedLocation(*closestPL));
        drawMap(Markers);
    }
}

void Canvas::resetMouseHoverHandle() {
    mouseHoverHandle_.reset();
    activeLap_.reset();
    if (activeHandle_) activeHandle_->setMarkerDrawer(markerDrawer(MarkerType::Handle));
    activeHandle_.reset();
}

void Canvas::drawActiveHandle(const OptPL& pl) {
    if (!currentSession_) return;
    if (activeHandle_) activeHandle_->setMarkerDrawer(markerDrawer(MarkerType::Handle));
    activeHandle_.reset();
    activeLap_.reset();
    const std::optional<PointD> location = currentSession_->adjustedRoute()->getLocationFromParameterizedLocation(pl);
    if (pl && location) {
        const GeneralMatrix m = currentSession_->getTransformationMatrixFromParameterizedLocation(*pl);
        mouseHoverHandle_ = std::make_shared<Handle>(*pl, *location, m, markerDrawer(MarkerType::MouseHover));
    } else {
        mouseHoverHandle_.reset();
    }
    drawMap(Markers);
}

HandlePtr Canvas::getClosestHandle(const PointD& location, double& distance) const {
    HandlePtr closest;
    double closestDistance = 0.0;
    for (const auto& h : currentSession_->handles()) {
        const double d = LinearAlgebraUtil::distancePointToPoint(location, h->location());
        if (!closest || d < closestDistance) {
            closest = h;
            closestDistance = d;
        }
    }
    distance = closestDistance;
    return closest;
}

LapPtr Canvas::getClosestLap(const PointD& location, double& distance) const {
    LapPtr closest;
    double closestDistance = 0.0;
    for (const auto& lap : *currentSession_->laps()) {
        const OptPL pl = currentSession_->route()->getParameterizedLocationFromTime(lap->time());
        const std::optional<PointD> lapLocation = currentSession_->adjustedRoute()->getLocationFromParameterizedLocation(pl);
        if (!lapLocation) continue;  // FastRoute: lap outside the route
        const double d = LinearAlgebraUtil::distancePointToPoint(location, *lapLocation);
        if (!closest || d < closestDistance) {
            closest = lap;
            closestDistance = d;
        }
    }
    distance = closestDistance;
    return closest;
}

void Canvas::createAdjustedRoutes() {
    for (const auto& session : *document_->sessions()) session->createAdjustedRoute();
}

void Canvas::drawRoutes(QImage& target, const QImage& mapImage, Document::RouteDrawingMode mode, const SessionSettingsPtr& sessionSettings) {
    if (target.isNull() || mapImage.isNull()) return;
    const std::vector<SessionPtr> sessionsToDraw =
        currentMouseTool_ != MouseTool::AdjustRoute ? getSessions(sessionsToDraw_) : getSessions(SessionDrawingMode::Current);
    QPainter g(&target);
    g.setCompositionMode(QPainter::CompositionMode_Source);
    g.drawImage(0, 0, mapImage);
    g.setCompositionMode(QPainter::CompositionMode_SourceOver);
    g.setRenderHint(QPainter::Antialiasing);  // SmoothingMode.AntiAlias
    document_->drawRoutes(sessionsToDraw, zoom_, g, mapImage, mode, colorCodingAttribute_, secondaryColorCodingAttribute_, sessionSettings);
}

std::vector<SessionPtr> Canvas::getSessions(SessionDrawingMode mode) const {
    std::vector<SessionPtr> result;
    switch (mode) {
        case SessionDrawingMode::None:
            break;
        case SessionDrawingMode::Current:
            if (currentSession_) result.push_back(currentSession_);
            break;
        case SessionDrawingMode::Selected:
            result.assign(selectedSessions_.begin(), selectedSessions_.end());
            break;
        case SessionDrawingMode::All:
            result.assign(document_->sessions()->begin(), document_->sessions()->end());
            break;
    }
    return result;
}

void Canvas::drawMarkers(QPainter& g) const {
    if (!currentSession_ || !currentSession_->adjustedRoute()) return;
    if (currentMouseTool_ == MouseTool::AdjustRoute) {
        for (const auto& handle : currentSession_->handles())
            if (handle->markerDrawer()) handle->markerDrawer()->draw(g, zoom_ * handle->location(), zoom_);
    }
    if (mouseHoverHandle_ && mouseHoverHandle_->markerDrawer())
        mouseHoverHandle_->markerDrawer()->draw(g, zoom_ * mouseHoverHandle_->location(), zoom_);
    const IMarkerDrawerPtr lapDrawer = markerDrawer(MarkerType::Lap);
    if (!lapDrawer) return;
    for (const auto& lap : *currentSession_->laps()) {
        if (lap->lapType() == LapType::Lap || (lap->lapType() == LapType::Stop && currentSession_->route()->segments().size() > 1)) {
            const OptPL pl = currentSession_->route()->getParameterizedLocationFromTime(lap->time());
            const std::optional<PointD> location = currentSession_->adjustedRoute()->getLocationFromParameterizedLocation(pl);
            if (location) lapDrawer->draw(g, zoom_ * *location, zoom_);
        }
    }
}

void Canvas::zoomToFit(double maxZoom) {
    if (!document_ || !document_->map() || document_->map()->image().isNull()) return;
    const QSize mapSize = document_->map()->image().size();
    const double fit = std::min(static_cast<double>(canvasPanel_->width()) / mapSize.width(),
                                static_cast<double>(canvasPanel_->height()) / mapSize.height());
    setZoom(std::min(fit, maxZoom));
}

void Canvas::resizeCanvas() {
    if (document_ && document_->map()) {
        updateScrollbarProperties();
        if (!scrXVisible_) setScrX(0);
        if (!scrYVisible_) setScrY(0);
        setScrX(std::min(scrX_->value(), scrXMax() + 1));
        setScrY(std::min(scrY_->value(), scrYMax() + 1));
        updateBackBuffer();
    } else {
        layoutChildren();
    }
}

void Canvas::layoutChildren() {
    const int sb = style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, this);
    const int w = width() - (scrYVisible_ ? sb : 0);
    const int h = height() - (scrXVisible_ ? sb : 0);
    canvasPanel_->setGeometry(0, 0, std::max(0, w), std::max(0, h));
    scrY_->setVisible(scrYVisible_);
    scrX_->setVisible(scrXVisible_);
    bottomRightPanel_->setVisible(scrXVisible_ && scrYVisible_);
    if (scrYVisible_) scrY_->setGeometry(width() - sb, 0, sb, h);
    if (scrXVisible_) scrX_->setGeometry(0, height() - sb, w, sb);
    if (scrXVisible_ && scrYVisible_) bottomRightPanel_->setGeometry(width() - sb, height() - sb, sb, sb);
}

void Canvas::updateScrollbarProperties() {
    if (zoomedMapImage_.isNull()) {
        layoutChildren();
        return;
    }
    const int sb = style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, this);
    const QSize mapSize = zoomedMapImage_.size();
    scrXVisible_ = width() < mapSize.width();
    scrYVisible_ = height() - (scrXVisible_ ? sb : 0) < mapSize.height();
    scrXVisible_ = width() - (scrYVisible_ ? sb : 0) < mapSize.width();
    scrYVisible_ = height() - (scrXVisible_ ? sb : 0) < mapSize.height();
    layoutChildren();
    scrXMaximum_ = mapSize.width();
    scrXLargeChange_ = canvasPanel_->width();
    scrYMaximum_ = mapSize.height();
    scrYLargeChange_ = canvasPanel_->height();
    const QSignalBlocker bx(scrX_), by(scrY_);
    scrX_->setRange(0, std::max(0, scrXMax()));
    scrX_->setPageStep(std::max(1, scrXLargeChange_));
    scrY_->setRange(0, std::max(0, scrYMax()));
    scrY_->setPageStep(std::max(1, scrYLargeChange_));
}

void Canvas::setScrX(int v) { scrX_->setValue(std::clamp(v, 0, std::max(0, scrXMax()))); }
void Canvas::setScrY(int v) { scrY_->setValue(std::clamp(v, 0, std::max(0, scrYMax()))); }

void Canvas::centerMap(const PointD& p) {
    const PointD zp = zoom_ * p;
    if (scrXVisible_) {
        const int v = static_cast<int>(zp.x - canvasSize().width() / 2.0);
        setScrX(std::min(std::max(v, 0), scrXMax()));
    } else {
        setScrX(0);
    }
    if (scrYVisible_) {
        const int v = static_cast<int>(zp.y - canvasSize().height() / 2.0);
        setScrY(std::min(std::max(v, 0), scrYMax()));
    } else {
        setScrY(0);
    }
    canvasPanel_->update();
}

RectangleD Canvas::getViewport() const {
    return RectangleD(scrX_->value() / zoom_, scrY_->value() / zoom_, canvasSize().width() / zoom_, canvasSize().height() / zoom_);
}

void Canvas::ensureLegIsVisible(const RectangleD& rect, bool allowZoomChange) {
    const RectangleD viewport = getViewport();
    const double m = std::min(viewport.width(), viewport.height());
    const RectangleD r(viewport.left() + 0.05 * m, viewport.top() + 0.05 * m, viewport.width() - 0.1 * m, viewport.height() - 0.1 * m);
    PointD p;
    if (rect.width() > r.width())
        p.x = rect.left() + rect.width() / 2.0;
    else if (rect.right() < r.left() || rect.left() > r.right())
        p.x = rect.center().x;
    else if (rect.left() < r.left())
        p.x = r.center().x + rect.left() - r.left();
    else if (rect.right() > r.right())
        p.x = r.center().x + rect.right() - r.right();
    else
        p.x = r.center().x;
    if (rect.height() > r.height())
        p.y = rect.top() + rect.height() / 2.0;
    else if (rect.bottom() < r.top() || rect.top() > r.bottom())
        p.y = rect.center().y;
    else if (rect.top() < r.top())
        p.y = r.center().y + rect.top() - r.top();
    else if (rect.bottom() > r.bottom())
        p.y = r.center().y + rect.bottom() - r.bottom();
    else
        p.y = r.center().y;
    if (p.x != r.center().x || p.y != r.center().y) centerMap(p);
    if (allowZoomChange && (rect.width() > r.width() || rect.height() > r.height())) {
        const double newZoom = std::min(r.width() / rect.width(), r.height() / rect.height()) * zoom_;
        setZoom(newZoom);
    }
}

void Canvas::ensureLegIsVisible(const PointD& p0, const PointD& p1) {
    const RectangleD viewport = getViewport();
    const double m = std::min(viewport.width(), viewport.height());
    const RectangleD r(viewport.left() + 0.05 * m, viewport.top() + 0.05 * m, viewport.width() - 0.1 * m, viewport.height() - 0.1 * m);
    PointD p;
    if (std::abs(p1.x - p0.x) > r.width())
        p.x = (p0.x + p1.x) / 2.0;
    else if (std::min(p0.x, p1.x) < r.left())
        p.x = r.center().x - (r.left() - std::min(p0.x, p1.x));
    else if (std::max(p0.x, p1.x) > r.right())
        p.x = r.center().x + (std::max(p0.x, p1.x) - r.right());
    else
        p.x = viewport.center().x;
    if (std::abs(p1.y - p0.y) > r.width())  // (sic) Width, like the original
        p.y = (p0.y + p1.y) / 2.0;
    else if (std::min(p0.y, p1.y) < r.top())
        p.y = r.center().y - (r.top() - std::min(p0.y, p1.y));
    else if (std::max(p0.y, p1.y) > r.bottom())
        p.y = r.center().y + (std::max(p0.y, p1.y) - r.bottom());
    else
        p.y = viewport.center().y;
    if (p.x != viewport.center().x || p.y != viewport.center().y) centerMap(p);
}

void Canvas::createBackBuffer() {
    if (document_ && document_->map()) {
        zoomedMapImage_ = document_->createMapImage(zoom_);
        // An opaque map is painted without blending.
        const bool opaque = !document_->map()->image().hasAlphaChannel();
        routeImage_ = QImage(zoomedMapImage_.size(), opaque ? QImage::Format_RGB32 : QImage::Format_ARGB32_Premultiplied);
        routeImage_.fill(Qt::transparent);
    }
}

// ---------------------------------------------------------------------------------------------
// Actions

void Canvas::addLap(const ParameterizedLocation& parameterizedLocation, bool showLapTimeForm) {
    DateTime time = currentSession_->route()->getTimeFromParameterizedLocation(parameterizedLocation);
    time = time.addTicks(-(time.ticks() % 10000000));
    if (showLapTimeForm) {
        LapTimeForm form(this);
        form.setInitialTime(time);
        form.setSession(currentSession_);
        if (form.exec() != QDialog::Accepted) return;
        time = form.time();
    }
    if (!currentSession_->laps()->exists(time)) {
        executeAction(std::make_shared<actions::AddLapAction>(std::make_shared<Lap>(time, LapType::Lap), currentSession_));
        drawMap(Route | Markers);
    }
}

void Canvas::deleteLap(const LapPtr& lap) {
    executeAction(std::make_shared<actions::DeleteLapAction>(lap, currentSession_));
    drawMap(Markers);
}

void Canvas::executeAction(const actions::IActionPtr& action) {
    action->execute();
    emit actionPerformed(action);
}

void Canvas::cut(const ParameterizedLocation& parameterizedLocation) { cut(parameterizedLocation, std::nullopt); }

void Canvas::cut(const ParameterizedLocation& parameterizedLocation, std::optional<DateTime> time) {
    if (!time) time = currentSession_->route()->getTimeFromParameterizedLocation(parameterizedLocation);
    RouteCutForm form(this);
    form.setInitialTime(*time);
    const double distance =
        currentSession_->route()->getAttributeFromParameterizedLocation(WaypointAttribute::Distance, parameterizedLocation).value_or(0.0);
    const double totalDistance = currentSession_->route()->lastWaypoint()->attributes().at(WaypointAttribute::Distance).value_or(0.0);
    form.setCutType(!(distance < totalDistance / 2.0) ? CutType::After : CutType::Before);
    if (form.exec() == QDialog::Accepted) {
        mouseHoverHandle_.reset();
        executeAction(std::make_shared<actions::CutRouteAction>(currentSession_, form.time(), form.cutType()));
        drawMap(Route | Markers);
    }
}

void Canvas::deleteActiveHandle() {
    executeAction(std::make_shared<actions::DeleteHandleAction>(activeHandle_, currentSession_));
    drawMap(Route | Markers);
}

void Canvas::beginActiveHandleMoving() {
    const PointD p = PointD(mouseInfo_.mouseDownArgs->x() - origo_.x() + scrX_->value(),
                            mouseInfo_.mouseDownArgs->y() - origo_.y() + scrY_->value()) /
                     zoom_;
    activeHandle_->setLocation(p - activeHandleOffset_);
    activeHandle_->setMarkerDrawer(markerDrawer(MarkerType::MovingActiveHandle));
    isNewHandle_ = !currentSession_->containsHandle(activeHandle_);
    if (isNewHandle_) {
        currentSession_->addHandle(activeHandle_);
        isNewHandle_ = true;
    }
    movingActiveHandleNow_ = true;
    currentSession_->updateHandle(activeHandle_);
    drawMap(Route | Markers);
}

void Canvas::endActiveHandleMoving() {
    movingActiveHandleNow_ = false;
    if (isNewHandle_)
        executeAction(std::make_shared<actions::AddHandleAction>(activeHandle_, currentSession_));
    else
        executeAction(std::make_shared<actions::MoveHandleAction>(activeHandle_, currentSession_, activeHandleOldLocation_));
    drawMap(Route | Markers);
}

void Canvas::endActiveLapMoving() {
    movingActiveLapNow_ = false;
    if (!currentSession_->laps()->exists(activeLap_->time(), 2)) {
        executeAction(std::make_shared<actions::EditLapAction>(activeLap_, oldActiveLap_, currentSession_));
        drawMap(Route | Markers);
    } else {
        activeLap_->setTime(oldActiveLap_->time());
    }
}

QCursor Canvas::getCursor(MouseTool mouseTool) {
    static std::map<MouseTool, QCursor> cache;
    QString name;
    switch (mouseTool) {
        case MouseTool::ZoomIn: name = "ZoomIn"; break;
        case MouseTool::ZoomOut: name = "ZoomOut"; break;
        case MouseTool::Cut: name = "Cut"; break;
        case MouseTool::MoveMap: name = "MoveMap"; break;
        default: return QCursor(Qt::ArrowCursor);  // AdjustRoute / Lap cursors are not in the resources
    }
    const auto it = cache.find(mouseTool);
    if (it != cache.end()) return it->second;
    QCursor cursor(Qt::ArrowCursor);
    QFile f(":/cursors/" + name + ".cur");
    if (f.open(QIODevice::ReadOnly)) {
        const QByteArray bytes = f.readAll();
        QImage image = QImage::fromData(bytes, "cur");
        if (image.isNull()) image = QImage::fromData(bytes, "ico");
        if (image.isNull()) {
            // Patch the resource type (2 = cursor) to icon (1) for the ico reader.
            QByteArray icoBytes = bytes;
            if (icoBytes.size() > 4) icoBytes[2] = 1;
            image = QImage::fromData(icoBytes, "ico");
        }
        if (!image.isNull() && bytes.size() >= 14) {
            const auto u16 = [&](int o) { return static_cast<int>(static_cast<uchar>(bytes[o]) | (static_cast<uchar>(bytes[o + 1]) << 8)); };
            cursor = QCursor(QPixmap::fromImage(image), u16(10), u16(12));
        }
    }
    cache[mouseTool] = cursor;
    return cursor;
}

void Canvas::zoomIn() {
    if (!mouseInfo_.mouseDownArgs || !mouseInfo_.mouseUpArgs) return;
    const auto& down = *mouseInfo_.mouseDownArgs;
    const auto& up = *mouseInfo_.mouseUpArgs;
    // Port of the original rectangle calculation (including subtracting origo from the size).
    const QRect rect(std::min(down.x(), up.x()) - origo_.x(), std::min(down.y(), up.y()) - origo_.y(),
                     std::abs(up.x() - down.x()) - origo_.x(), std::abs(up.y() - down.y()) - origo_.y());
    const PointD p = PointD(scrX_->value() + rect.left() + rect.width() / 2.0, scrY_->value() + rect.top() + rect.height() / 2.0) / zoom_;
    const double factor = (rect.width() <= 0 || rect.height() <= 0)
                              ? 4.0 / 3.0
                              : std::min(static_cast<double>(canvasPanel_->width()) / rect.width(),
                                         static_cast<double>(canvasPanel_->height()) / rect.height());
    setZoom(zoom_ * factor);
    centerMap(p);
}

void Canvas::zoomOut() {
    const PointD p = PointD(scrX_->value() + mouseInfo_.mouseDownArgs->x() - origo_.x(), scrY_->value() + mouseInfo_.mouseDownArgs->y() - origo_.y()) / zoom_;
    setZoom(zoom_ * 0.75);
    centerMap(p);
}

// ---------------------------------------------------------------------------------------------
// Events

void Canvas::resizeEvent(QResizeEvent* e) {
    QWidget::resizeEvent(e);
    resizeCanvas();
}

bool Canvas::eventFilter(QObject* watched, QEvent* event) {
    if (watched == canvasPanel_) {
        switch (event->type()) {
            case QEvent::Paint: {
                auto* pe = static_cast<QPaintEvent*>(event);
                QPainter p(canvasPanel_);
                paintPanel(p, pe->rect());
                return true;
            }
            case QEvent::MouseButtonPress:
            case QEvent::MouseButtonDblClick:
                panelMouseDown(static_cast<QMouseEvent*>(event));
                return true;
            case QEvent::MouseMove:
                panelMouseMove(static_cast<QMouseEvent*>(event));
                return true;
            case QEvent::MouseButtonRelease:
                panelMouseUp(static_cast<QMouseEvent*>(event));
                return true;
            case QEvent::Wheel:
                panelMouseWheel(static_cast<QWheelEvent*>(event));
                return true;
            case QEvent::Leave:
                emit mouseLeave();
                break;
            default:
                break;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void Canvas::panelMouseDown(QMouseEvent* e) {
    // FastRoute: the left button uses the tool and the right one moves the map. Other buttons do nothing (pressing the
    // wheel used to work like the left button), nor does a second button during a drag.
    if (e->button() != Qt::LeftButton && e->button() != Qt::RightButton) return;
    if (movingMapWithMouseNow_ || movingActiveHandleNow_ || movingActiveLapNow_) return;
    canvasPanel_->setFocus();
    modifiers_ = e->modifiers();
    mouseInfo_.mouseDownArgs = MouseArgs{e->position().toPoint(), e->button()};
    if (!document_ || !currentSession_) {
        return;
    }
    if (e->button() == Qt::RightButton) {
        if (scrXVisible_ || scrYVisible_) beginMoveMapWithMouse();
        return;
    }
    const bool ctrl = (modifiers_ & Qt::ControlModifier) != 0;
    switch (currentMouseTool_) {
        case MouseTool::AdjustRoute:
            if (mouseHoverHandle_) {
                activeHandle_ = mouseHoverHandle_;
                activeHandleOldLocation_ = activeHandle_->location();
                const PointD p = PointD(mouseInfo_.mouseDownArgs->x() + scrX_->value() - origo_.x(),
                                        mouseInfo_.mouseDownArgs->y() + scrY_->value() - origo_.y()) /
                                 zoom_;
                activeHandleOffset_ = p - mouseHoverHandle_->location();
                beginActiveHandleMoving();
            } else if (activeHandle_) {
                if (ctrl) {
                    deleteActiveHandle();
                    break;
                }
                beginActiveHandleMoving();
                activeHandle_->setMarkerDrawer(markerDrawer(MarkerType::MovingActiveHandle));
            } else {
                beginMoveMapWithMouse();
            }
            break;
        case MouseTool::ZoomOut:
            zoomOut();
            break;
        case MouseTool::Cut: {
            HandlePtr handle;
            if (activeHandle_)
                handle = activeHandle_;
            else if (mouseHoverHandle_)
                handle = mouseHoverHandle_;
            else
                beginMoveMapWithMouse();
            if (handle) {
                DateTime value;
                if (handle->time()) {
                    value = *handle->time();
                } else {
                    value = currentSession_->route()->getTimeFromParameterizedLocation(handle->parameterizedLocation());
                    value = DateTime(10000000LL * static_cast<int64_t>(std::nearbyint(value.ticks() / 10000000.0)), value.kind());
                }
                cut(handle->parameterizedLocation(), value);
            }
            break;
        }
        case MouseTool::Lap:
            if (ctrl) {
                if (activeLap_ && activeLap_->lapType() == LapType::Lap) {
                    executeAction(std::make_shared<actions::DeleteLapAction>(activeLap_, currentSession_));
                    activeLap_.reset();  // FastRoute: the lap no longer exists
                    mouseHoverHandle_.reset();
                    drawMap(Markers);
                } else if (!activeLap_) {
                    beginMoveMapWithMouse();
                }
            } else if (activeLap_ && activeLap_->lapType() == LapType::Lap) {
                movingActiveLapNow_ = true;
                oldActiveLap_ = activeLap_->clone();
            } else if (!activeLap_) {
                HandlePtr handle;
                if (activeHandle_)
                    handle = activeHandle_;
                else if (mouseHoverHandle_)
                    handle = mouseHoverHandle_;
                else
                    beginMoveMapWithMouse();
                if (handle) {
                    const bool showLapTimeForm = (modifiers_ & Qt::ShiftModifier) != 0;
                    addLap(handle->parameterizedLocation(), showLapTimeForm);
                }
            }
            break;
        case MouseTool::ZoomIn:
            break;
        default:
            beginMoveMapWithMouse();
            break;
    }
}

void Canvas::panelMouseMove(QMouseEvent* e) {
    modifiers_ = e->modifiers();
    const std::optional<MouseArgs> previousMoveArgs = mouseInfo_.mouseMoveArgs;
    mouseInfo_.mouseMoveArgs = MouseArgs{e->position().toPoint(), Qt::NoButton};
    if (!document_) return;
    if (movingMapWithMouseNow_) {
        if (mouseInfo_.mouseDownArgs && (e->buttons() & mouseInfo_.mouseDownArgs->button)) {
            moveMapWithMouse();
            return;
        }
        // The button was released where the panel could not see it.
        endMoveMapWithMouse();
        mouseInfo_.mouseDownArgs.reset();
    }
    switch (currentMouseTool_) {
        case MouseTool::Pointer:
        case MouseTool::AdjustRoute:
        case MouseTool::Cut:
        case MouseTool::Lap:
            checkMouseHovering();
            break;
        case MouseTool::ZoomIn:
            if (mouseInfo_.mouseDownArgs && (e->buttons() & Qt::LeftButton)) {
                rubberBand_ = QRect(mouseInfo_.mouseDownArgs->location, mouseInfo_.mouseMoveArgs->location).normalized();
                canvasPanel_->update();
            }
            break;
        default:
            break;
    }
    (void)previousMoveArgs;
}

void Canvas::panelMouseUp(QMouseEvent* e) {
    modifiers_ = e->modifiers();
    // Only the button that started the drag ends it.
    if (!mouseInfo_.mouseDownArgs || e->button() != mouseInfo_.mouseDownArgs->button) return;
    mouseInfo_.mouseUpArgs = MouseArgs{e->position().toPoint(), e->button()};
    preventScrollEvents_ = false;
    if (movingMapWithMouseNow_) {
        endMoveMapWithMouse();
    } else if (document_ && currentSession_ && e->button() == Qt::LeftButton) {
        switch (currentMouseTool_) {
            case MouseTool::AdjustRoute:
                if (movingActiveHandleNow_) endActiveHandleMoving();
                if (activeHandle_) {
                    activeHandle_->setMarkerDrawer(markerDrawer(MarkerType::Handle));
                    activeHandle_.reset();
                }
                break;
            case MouseTool::ZoomIn:
                if (rubberBand_) {
                    rubberBand_.reset();
                    canvasPanel_->update();
                }
                zoomIn();
                break;
            case MouseTool::Lap:
                if (movingActiveLapNow_) endActiveLapMoving();
                break;
            default:
                break;
        }
    }
    mouseInfo_.reset();
}

void Canvas::panelMouseWheel(QWheelEvent* e) {
    const int delta = e->angleDelta().y() != 0 ? e->angleDelta().y() : e->angleDelta().x();
    const int sign = (delta > 0) - (delta < 0);
    if (e->modifiers() & Qt::ControlModifier)
        setZoom(zoom_ + 0.1 * sign);
    else if (e->modifiers() & Qt::ShiftModifier)
        setScrX(std::max(0, std::min(scrXMax(), scrX_->value() - sign * 10)));
    else
        setScrY(std::max(0, std::min(scrYMax(), scrY_->value() - sign * 10)));
    if (movingMapWithMouseNow_ && mouseInfo_.mouseDownArgs) {
        // The drag goes on from the new place instead of jumping back.
        mouseInfo_.mouseDownArgs->location = e->position().toPoint();
        rememberScrollPosition();
    }
    e->accept();
}

void Canvas::keyPressEvent(QKeyEvent* e) {
    if (e->modifiers() == Qt::ControlModifier && (e->key() == Qt::Key_Plus || e->key() == Qt::Key_Equal)) {
        setZoom(zoom_ * (4.0 / 3.0));
        return;
    }
    if (e->modifiers() == Qt::ControlModifier && e->key() == Qt::Key_Minus) {
        setZoom(zoom_ * 0.75);
        return;
    }
    QWidget::keyPressEvent(e);
}

}  // namespace fr::ui
