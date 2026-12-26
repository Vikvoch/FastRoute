#include "core/Session.h"

#include "core/AdjustedRoute.h"
#include "core/ColorRange.h"
#include "core/DefaultAdjustedWaypointCreator.h"
#include "core/GraphicsUtil.h"
#include "core/LapCollection.h"
#include "core/LinearAlgebraUtil.h"
#include "core/Route.h"
#include "core/RouteAdjustmentManager.h"
#include "core/RouteLineSettings.h"
#include "core/SessionCollection.h"
#include "core/SessionInfo.h"
#include "core/SessionSettings.h"
#include "core/Transformation.h"

#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPolygonF>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace fr {

namespace {

// ---------------------------------------------------------------------------
// Route line rendering (private classes RouteLineVertex / RouteLine of the original)
// ---------------------------------------------------------------------------
struct RouteLineVertex {
    PointD location;
    QColor color;
    std::optional<QColor> secondaryColor;
    ParameterizedLocation parameterizedLocation;
    double alphaAdjustment = 0.0;

    void setAlphaAdjustment(double value) {
        if (value < -1.0 || value > 1.0) throw Exception(QStringLiteral("Alpha adjustment must be between -1 and 1, inclusive."));
        alphaAdjustment = value;
    }
};

// Emulates System.Drawing.Drawing2D.GraphicsPath figure building (AddLine / AddArc connect to the previous point).
class PathBuilder {
public:
    PathBuilder() { path_.setFillRule(Qt::WindingFill); }

    void addLine(const PointD& p0, const PointD& p1) {
        if (!started_) {
            path_.moveTo(p0.toQPointF());
            started_ = true;
        } else {
            path_.lineTo(p0.toQPointF());
        }
        path_.lineTo(p1.toQPointF());
    }

    // GDI+ angles: degrees clockwise from +x in y-down space; Qt: counter-clockwise -> negate.
    void addArc(const QRectF& rect, float startAngle, float sweepAngle) {
        if (!started_) {
            path_.arcMoveTo(rect, -static_cast<double>(startAngle));
            started_ = true;
        }
        path_.arcTo(rect, -static_cast<double>(startAngle), -static_cast<double>(sweepAngle));
    }

    const QPainterPath& path() const { return path_; }

private:
    QPainterPath path_;
    bool started_ = false;
};

constexpr double RadToDeg = 180.0 / std::numbers::pi;

QRectF arcRect(const PointD& center, double radius) {
    const double r = std::abs(radius);
    return QRectF(static_cast<float>(center.x - r), static_cast<float>(center.y - r), static_cast<float>(2.0 * r), static_cast<float>(2.0 * r));
}

int sign(double v) { return (v > 0.0) - (v < 0.0); }

// Creates the outline of the line part between offsets t0 and t1 (perpendicular to the line direction) for the
// line p1 -> p2, with d0 / d2 being the directions of the previous and next line parts (for mitered/rounded joins).
QPainterPath createPath(const PointD& p1, const PointD& p2, const PointD& d0, const PointD& d2, double t0, double t1, bool /*isStartOfLine*/,
                        bool /*isEndOfLine*/) {
    using LA = LinearAlgebraUtil;
    const PointD d1 = p2 - p1;
    const PointD normal0 = LA::getNormalVector(d0);
    const PointD normal1 = LA::getNormalVector(d1);
    const PointD normal2 = LA::getNormalVector(d2);
    const PointD normalStartJoin = LA::getNormalVector(LA::normalize(d0) + LA::normalize(d1));
    const PointD normalEndJoin = LA::getNormalVector(LA::normalize(d1) + LA::normalize(d2));
    const bool sameDirectionAtStart = std::abs(LA::getAngleR(d0) - LA::getAngleR(d1)) < 1E-06;
    const bool sameDirectionAtEnd = std::abs(LA::getAngleR(d1) - LA::getAngleR(d2)) < 1E-06;

    const PointD previousOuterStart = p1 + t0 * normal0;
    const PointD outerStart = p1 + t0 * normal1;
    const PointD outerEnd = p2 + t0 * normal1;
    const PointD nextOuterEnd = p2 + t0 * normal2;
    const PointD previousInnerStart = p1 + t1 * normal0;
    const PointD innerStart = p1 + t1 * normal1;
    const PointD innerEnd = p2 + t1 * normal1;
    const PointD nextInnerEnd = p2 + t1 * normal2;

    PathBuilder path;
    double outerStartParameter;
    const bool outerStartIntersects = LA::lineInfiniteLineIntersect(outerStart, outerEnd, previousOuterStart, d0, outerStartParameter);
    double outerEndParameter;
    const bool outerEndIntersects = LA::lineInfiniteLineIntersect(outerStart, outerEnd, nextOuterEnd, d2, outerEndParameter);
    double innerStartParameter;
    const bool innerStartIntersects = LA::lineInfiniteLineIntersect(innerStart, innerEnd, previousInnerStart, d0, innerStartParameter);
    double innerEndParameter;
    const bool innerEndIntersects = LA::lineInfiniteLineIntersect(innerStart, innerEnd, nextInnerEnd, d2, innerEndParameter);

    // Outer edge (offset t0), from start to end.
    if (outerStartParameter < 0.0 && std::abs(t0) > 0.0) {
        const auto startAngle = static_cast<float>(RadToDeg * LA::getAngleR(t0 * normalStartJoin));
        const auto sweepAngle = static_cast<float>(RadToDeg * LA::getAngleR(normalStartJoin, normal1));
        path.addArc(arcRect(p1, t0), startAngle, sweepAngle);
    }
    PointD lineStart = sameDirectionAtStart ? outerStart : (!outerStartIntersects ? outerStart : (outerStart + outerStartParameter * (outerEnd - outerStart)));
    PointD lineEnd = sameDirectionAtEnd ? outerEnd : (!outerEndIntersects ? outerEnd : (outerStart + outerEndParameter * (outerEnd - outerStart)));
    path.addLine(lineStart, lineEnd);
    PointD lastPoint;
    if (outerEndParameter > 1.0 && std::abs(t0) > 0.0) {
        const auto startAngle = static_cast<float>(RadToDeg * LA::getAngleR(t0 * normal1));
        const auto sweepAngle = static_cast<float>(RadToDeg * LA::getAngleR(normal1, normalEndJoin));
        path.addArc(arcRect(p2, t0), startAngle, sweepAngle);
        lastPoint = p2 + t0 * normalEndJoin;
    } else {
        lastPoint = lineEnd;
    }
    if (sign(t0) != sign(t1) && t0 != 0.0 && t1 != 0.0) path.addLine(lastPoint, p2);

    // Inner edge (offset t1), from end back to start.
    lineStart = (sameDirectionAtStart || !innerStartIntersects) ? innerStart : (innerStart + innerStartParameter * (innerEnd - innerStart));
    lineEnd = (sameDirectionAtEnd || !innerEndIntersects) ? innerEnd : (innerStart + innerEndParameter * (innerEnd - innerStart));
    if (innerEndParameter > 1.0 && std::abs(t1) > 0.0) {
        const auto startAngle = static_cast<float>(RadToDeg * LA::getAngleR(t1 * normalEndJoin));
        const auto sweepAngle = static_cast<float>(RadToDeg * LA::getAngleR(normalEndJoin, normal1));
        path.addArc(arcRect(p2, t1), startAngle, sweepAngle);
    }
    path.addLine(lineEnd, lineStart);
    if (innerStartParameter < 0.0 && std::abs(t1) > 0.0) {
        const auto startAngle = static_cast<float>(RadToDeg * LA::getAngleR(t1 * normal1));
        const auto sweepAngle = static_cast<float>(RadToDeg * LA::getAngleR(normal1, normalStartJoin));
        path.addArc(arcRect(p1, t1), startAngle, sweepAngle);
        lastPoint = p1 + t1 * normalStartJoin;
    } else {
        lastPoint = lineStart;
    }
    if (sign(t0) != sign(t1) && t0 != 0.0 && t1 != 0.0) path.addLine(lastPoint, p1);
    return path.path();
}

struct RouteLine {
    QPainterPath linePath;
    QPainterPath leftLinePath;
    QPainterPath rightLinePath;
    std::optional<QPainterPath> maskPath;

    // lineWidth and maskWidth in pixels of the zoomed map.
    RouteLine(const RouteLineVertex& startVertex, const RouteLineVertex& endVertex, const RouteLineVertex* previousVertex,
              const RouteLineVertex* nextVertex, double lineWidth, double maskWidth, double zoom, bool splitLine) {
        PointD previous = zoom * (previousVertex ? *previousVertex : startVertex).location;
        const PointD start = zoom * startVertex.location;
        const PointD end = zoom * endVertex.location;
        PointD next = zoom * (nextVertex ? *nextVertex : endVertex).location;
        const PointD startDirection = LinearAlgebraUtil::normalize(start - previous);
        if (previous.x == start.x && previous.y == start.y) previous = start - startDirection;
        if (next.x == end.x && next.y == end.y) next = end + startDirection;
        const bool isStart = previousVertex == nullptr;
        const bool isEnd = nextVertex == nullptr;
        if (splitLine) {
            leftLinePath = createPath(start, end, start - previous, next - end, -lineWidth / 2.0, 0.0, isStart, isEnd);
            rightLinePath = createPath(start, end, start - previous, next - end, lineWidth / 2.0, 0.0, isStart, isEnd);
        } else {
            linePath = createPath(start, end, start - previous, next - end, lineWidth / 2.0, -lineWidth / 2.0, isStart, isEnd);
        }
        if (maskWidth > 0.0) {
            const QPainterPath leftMask =
                createPath(start, end, start - previous, next - end, lineWidth / 2.0 + maskWidth, lineWidth / 2.0, isStart, isEnd);
            const QPainterPath rightMask = createPath(start, end, start - previous, next - end, -lineWidth / 2.0 - maskWidth,
                                                      -lineWidth / 2.0, isStart, isEnd);
            QPainterPath mask;
            mask.addPath(leftMask);
            mask.addPath(rightMask);
            mask.setFillRule(Qt::WindingFill);
            maskPath = mask;
        }
    }
};

// FastRoute: draws the line for a zoomed out map, where it is wide compared to the distance between the vertices. All the edges
// are below all the colors, and each part replaces what is under it, so that the parts join without gaps and dark spots.
void drawJoinedRouteLine(QPainter& painter, const std::vector<RouteLineVertex>& vertices, double zoom, double width, double maskWidth,
                         const QColor& maskColor, bool split) {
    const double margin = width / 2.0 + maskWidth + 2.0;
    QPolygonF points;
    for (const auto& vertex : vertices) points.append((zoom * vertex.location).toQPointF());
    QRect area = points.boundingRect().adjusted(-margin, -margin, margin, margin).toAlignedRect();
    if (painter.hasClipping()) area &= painter.clipBoundingRect().toAlignedRect();
    if (area.isEmpty()) return;
    QImage layer(area.size(), QImage::Format_ARGB32_Premultiplied);
    layer.fill(Qt::transparent);
    QPainter g(&layer);
    g.setRenderHint(QPainter::Antialiasing);
    g.setCompositionMode(QPainter::CompositionMode_Source);
    g.translate(-area.topLeft());
    const int count = static_cast<int>(vertices.size());
    const auto connected = [&](int i, int j) {
        return i >= 0 && j < count && vertices[i].parameterizedLocation.segmentIndex() == vertices[j].parameterizedLocation.segmentIndex();
    };
    if (maskWidth > 0.0) {
        for (int i = 0; i < count - 1; i++) {
            if (!connected(i, i + 1)) continue;
            g.setPen(QPen(GraphicsUtil::alphaAdjustColor(maskColor, vertices[i].alphaAdjustment), width + 2.0 * maskWidth, Qt::SolidLine, Qt::RoundCap));
            g.drawLine(points[i], points[i + 1]);
        }
    }
    for (int i = 0; i < count - 1; i++) {
        if (!connected(i, i + 1)) continue;
        const QColor color = GraphicsUtil::alphaAdjustColor(vertices[i].color, vertices[i].alphaAdjustment);
        if (width > 0.0) {
            g.setPen(QPen(color, width, Qt::SolidLine, Qt::RoundCap));
            g.drawLine(points[i], points[i + 1]);
        }
        if (split) {
            const RouteLine half(vertices[i], vertices[i + 1], connected(i - 1, i) ? &vertices[i - 1] : nullptr,
                                 connected(i + 1, i + 2) ? &vertices[i + 2] : nullptr, width, 0.0, zoom, true);
            g.fillPath(half.rightLinePath, GraphicsUtil::alphaAdjustColor(vertices[i].secondaryColor.value(), vertices[i].alphaAdjustment));
        }
    }
    g.end();
    painter.drawImage(area.topLeft(), layer);
}

double colorDistance(const QColor& c1, const QColor& c2) {
    const int da = c1.alpha() - c2.alpha();
    const int dr = c1.red() - c2.red();
    const int dg = c1.green() - c2.green();
    const int db = c1.blue() - c2.blue();
    return std::sqrt(static_cast<double>(da * da + dr * dr + dg * dg + db * db));
}

// Removes vertices that do not change the line visually (color and direction), merging their colors.
std::vector<RouteLineVertex> filterVertices(std::vector<RouteLineVertex> vertices) {
    std::vector<RouteLineVertex> list;
    const int count = static_cast<int>(vertices.size());
    int lastIncluded = 0;
    for (int i = 0; i < count; i++) {
        bool include = i == 0 || i == count - 1 || vertices[i].secondaryColor.has_value() || i - lastIncluded >= 10;
        if (!include) {
            const double distance =
                colorDistance(GraphicsUtil::alphaAdjustColor(vertices[lastIncluded].color, vertices[lastIncluded].alphaAdjustment),
                              GraphicsUtil::alphaAdjustColor(vertices[i].color, vertices[i].alphaAdjustment));
            if (distance >= 32.0) {
                include = true;
            } else {
                double lineParameter;
                const double d = LinearAlgebraUtil::closestDistancePointToLine(vertices[i].location, vertices[lastIncluded].location,
                                                                                vertices[i + 1].location, lineParameter);
                if (d >= 0.5) include = true;
            }
        }
        if (!include) continue;
        if (!list.empty() && i - lastIncluded > 1) {
            std::vector<QColor> colors;
            for (int j = lastIncluded; j < i; j++) colors.push_back(vertices[j].color);
            // vertices[lastIncluded] is the same object as the last item in the list in the original.
            vertices[lastIncluded].color = GraphicsUtil::combineColors(colors);
            list.back().color = vertices[lastIncluded].color;
        }
        list.push_back(vertices[i]);
        lastIncluded = i;
    }
    return list;
}

}  // namespace

// ---------------------------------------------------------------------------
// Session
// ---------------------------------------------------------------------------
Session::Session() : sessionInfo_(std::make_shared<SessionInfo>()), settings_(std::make_shared<SessionSettings>()) {}

Session::Session(const RoutePtr& route, const LapCollectionPtr& laps, const QSize& mapSize, const SessionSettingsPtr& settings)
    : Session(route, laps, mapSize, GeneralMatrix(), route->centerLongLat(), settings) {}

Session::Session(const RoutePtr& route, const LapCollectionPtr& laps, const QSize& mapSize, const GeneralMatrix& initialTransformationMatrix,
                 const SessionSettingsPtr& settings)
    : Session(route, laps, mapSize, initialTransformationMatrix, std::nullopt, settings) {}

Session::Session(const RoutePtr& route, const LapCollectionPtr& laps, const QSize& mapSize, const GeneralMatrix& initialTransformationMatrix,
                 const std::optional<LongLat>& projectionOrigin, const SessionSettingsPtr& settings)
    : sessionInfo_(std::make_shared<SessionInfo>()) {
    route_ = route;
    route_->setSuppressWaypointAttributeCalculation(true);
    route_->setSmoothingIntervals(settings->smoothingIntervals());
    laps_ = laps;
    projectionOrigin_ = projectionOrigin ? *projectionOrigin : route->centerLongLat();
    settings_ = settings;
    initialTransformationMatrix_ = initialTransformationMatrix.isNull()
                                       ? RouteAdjustmentManager::createInitialTransformationMatrix(*route_, mapSize, projectionOrigin_)
                                       : initialTransformationMatrix;
    route_->setSuppressWaypointAttributeCalculation(false);
    initialize(true);
}

SessionInfoPtr Session::sessionInfo() const { return sessionInfo_ ? sessionInfo_ : std::make_shared<SessionInfo>(); }

std::vector<HandlePtr> Session::handles() const {
    std::vector<HandlePtr> list;
    for (const auto& handle : handles_)
        if (handle->type() == Handle::HandleType::Handle) list.push_back(handle);
    return list;
}

HandlePtr Session::startHandle() const { return handles_.count() <= 0 ? nullptr : handles_[0]; }

HandlePtr Session::endHandle() const { return handles_.count() != 0 ? handles_[handles_.count() - 1] : nullptr; }

void Session::setSettings(const SessionSettingsPtr& v) {
    settings_ = v;
    route_->setSmoothingIntervals(settings_->smoothingIntervals());
}

void Session::setAlphaAdjustmentChanges(const std::vector<AlphaAdjustmentChangePtr>& v) {
    alphaAdjustmentChanges_ = v;
    std::stable_sort(alphaAdjustmentChanges_.begin(), alphaAdjustmentChanges_.end(),
                     [](const AlphaAdjustmentChangePtr& a, const AlphaAdjustmentChangePtr& b) { return a->compareTo(*b) < 0; });
}

void Session::initialize(bool routeChanged) {
    setLapTimesToRoute(*route_);
    route_->calculateWaypointAttributes(routeChanged);
    route_->ensureUtcTimes();
    laps_->ensureUtcTimes();
    createAdjustedRoute();
}

void Session::updateHandle(const HandlePtr& h) {
    updateTransformationMatrices(h);
    createAdjustedRoute();
}

void Session::createAdjustedRoute() {
    adjustedRoute_ = std::make_shared<AdjustedRoute>();
    const auto& segments = route_->segments();
    for (size_t i = 0; i < segments.size(); i++) adjustedRoute_->segments().push_back(std::make_shared<AdjustedRouteSegment>());
    if (!startHandle()) {
        for (int j = 0; j < static_cast<int>(segments.size()); j++) {
            const auto& waypoints = segments[j]->waypoints();
            for (int k = 0; k < static_cast<int>(waypoints.size()); k++) {
                const PointD location = LinearAlgebraUtil::transform(waypoints[k]->longLat().project(projectionOrigin_), initialTransformationMatrix_);
                adjustedRoute_->segments()[j]->waypoints().push_back(std::make_shared<AdjustedWaypoint>(location, ParameterizedLocation(j, k)));
            }
        }
        return;
    }
    // Merge the handle locations and the waypoint locations, sorted by parameterized location (handles first).
    enum class PLKey { Handle = 0, Waypoint = 1 };
    struct PLWithKey {
        PLKey key;
        ParameterizedLocation pl;
    };
    std::vector<PLWithKey> list;
    for (const auto& handle : handles_) list.push_back({PLKey::Handle, handle->parameterizedLocation()});
    for (int l = 0; l < static_cast<int>(segments.size()); l++)
        for (int m = 0; m < static_cast<int>(segments[l]->waypoints().size()); m++) list.push_back({PLKey::Waypoint, ParameterizedLocation(l, m)});
    std::stable_sort(list.begin(), list.end(), [](const PLWithKey& a, const PLWithKey& b) {
        const int result = a.pl.compareTo(b.pl);
        if (result != 0) return result < 0;
        return static_cast<int>(a.key) < static_cast<int>(b.key);
    });
    HandlePtr handle = startHandle();
    int handleIndex = -1;
    for (const auto& item : list) {
        WaypointPtr waypoint;
        if (item.key == PLKey::Handle) {
            if (handleIndex < handles_.count() - 2 || handleIndex == -1) handleIndex++;
            handle = handles_[handleIndex];
            waypoint = route_->createWaypointFromParameterizedLocation(item.pl);
        } else {
            waypoint = segments[item.pl.segmentIndex()]->waypoints()[static_cast<size_t>(item.pl.value())];
        }
        const PointD location = LinearAlgebraUtil::transform(waypoint->longLat().project(projectionOrigin_), handle->transformationMatrix());
        adjustedRoute_->segments()[item.pl.segmentIndex()]->waypoints().push_back(std::make_shared<AdjustedWaypoint>(location, item.pl));
    }
}

QColor Session::getColorFromParameterizedLocation(const ParameterizedLocation& pl, WaypointAttribute colorCodingAttribute) const {
    const RouteLineSettingsPtr& routeLineSettings = settings_->routeLineSettingsCollection().at(colorCodingAttribute);
    std::optional<double> value = route_->getAttributeFromParameterizedLocation(colorCodingAttribute, pl);
    if (colorCodingAttribute == WaypointAttribute::MapReadingDuration && pl.isNode() &&
        route_->createWaypointFromParameterizedLocation(pl)->mapReadingState() == MapReadingState::EndReading)
        value = 0.0;
    return routeLineSettings->colorRange()->getColor(!value ? 0.0 : *value);
}

GeneralMatrix Session::getTransformationMatrixFromParameterizedLocation(const ParameterizedLocation& parameterizedLocation) const {
    switch (handles_.count()) {
        case 0: return initialTransformationMatrix_;
        case 1: return handles_[0]->transformationMatrix();
        default:
            for (int i = 0; i < handles_.count(); i++)
                if (parameterizedLocation <= handles_[i]->parameterizedLocation()) return handles_[i]->transformationMatrix();
            return endHandle()->transformationMatrix();
    }
}

double Session::getPixelScale() const {
    double sum = 0.0;
    const auto elapsedTime = [&](const WaypointPtr& w) { return w->attributes().at(WaypointAttribute::ElapsedTime).value(); };
    for (int i = 0; i < handles_.count() - 1; i++) {
        const double unitLength = LinearAlgebraUtil::getUnitLengthFromTransformationMatrix(handles_[i]->transformationMatrix().inverse());
        const double start = (i == 0) ? elapsedTime(route_->firstWaypoint())
                                      : route_->getAttributeFromParameterizedLocation(WaypointAttribute::ElapsedTime, handles_[i]->parameterizedLocation()).value();
        const double end = (i == handles_.count() - 2)
                               ? elapsedTime(route_->lastWaypoint())
                               : route_->getAttributeFromParameterizedLocation(WaypointAttribute::ElapsedTime, handles_[i + 1]->parameterizedLocation()).value();
        sum += unitLength * (end - start);
    }
    const double total = elapsedTime(route_->lastWaypoint()) - elapsedTime(route_->firstWaypoint());
    if (total != 0.0) return sum / total;
    return 0.0;
}

void Session::addHandle(const HandlePtr& h) { handles_.add(h); }

bool Session::removeHandle(const HandlePtr& h) { return handles_.remove(h); }

int Session::indexOfHandle(const HandlePtr& h) const { return handles_.indexOf(h); }

bool Session::containsHandle(const HandlePtr& h) const { return handles_.contains(h); }

HandleCollection::CutHandlesDataPtr Session::cutHandles(const ParameterizedLocation& parameterizedLocation, CutType cutType) {
    return handles_.cut(parameterizedLocation, cutType);
}

void Session::unCutHandles(const HandleCollection::CutHandlesData& cutHandlesData) { handles_.unCut(cutHandlesData); }

double Session::getLapDirectionFromParameterizedLocation(const ParameterizedLocation& pl) const {
    if (!laps_) return 0.0;
    const int lapIndex = getLapIndexFromParameterizedLocation(pl);
    const LongLat l0 = route_->getLocationFromParameterizedLocation(route_->getParameterizedLocationFromTime(laps_->at(lapIndex)->time()).value());
    const LongLat l1 = route_->getLocationFromParameterizedLocation(route_->getParameterizedLocationFromTime(laps_->at(lapIndex + 1)->time()).value());
    const LongLat projectionOrigin = l0 / 2.0 + l1 / 2.0;
    const PointD start = l0.project(projectionOrigin);
    const PointD end = l1.project(projectionOrigin);
    return LinearAlgebraUtil::anglifyD(LinearAlgebraUtil::toDegrees(LinearAlgebraUtil::getVectorDirectionR(start, end)), AngleStyle::N360CW);
}

void Session::drawRoute(double zoom, QPainter& painter, Document::RouteDrawingMode mode, WaypointAttribute colorCodingAttribute,
                        std::optional<WaypointAttribute> secondaryColorCodingAttribute, const SessionSettingsPtr& sessionSettings,
                        std::optional<double> lineZoom) const {
    const double widthFactor = lineZoom.value_or(zoom);
    const RouteLineSettingsPtr& routeLineSettings =
        (!sessionSettings ? settings_ : sessionSettings)->routeLineSettingsCollection().at(colorCodingAttribute);
    switch (mode) {
        case Document::RouteDrawingMode::Simple: {
            painter.save();
            QPen pen(routeLineSettings->monochromeColor(), static_cast<float>(widthFactor * routeLineSettings->monochromeWidth()));
            pen.setJoinStyle(Qt::RoundJoin);
            pen.setCapStyle(Qt::FlatCap);  // GDI+ default caps
            painter.setPen(pen);
            painter.setBrush(Qt::NoBrush);
            for (const auto& segment : adjustedRoute_->segments()) {
                if (segment->waypoints().size() > 1) {
                    QPolygonF points;
                    points.reserve(static_cast<qsizetype>(segment->waypoints().size()));
                    for (const auto& waypoint : segment->waypoints()) points.append((zoom * waypoint->location()).toQPointF());
                    painter.drawPolyline(points);
                }
            }
            painter.restore();
            break;
        }
        case Document::RouteDrawingMode::Extended: {
            const double width = widthFactor * routeLineSettings->width();
            const double maskWidth = routeLineSettings->maskVisible() ? widthFactor * routeLineSettings->maskWidth() : 0.0;
            // --- CreateRouteLineVertices ---
            const ParameterizedLocation startPL = adjustedRoute_->getFirstParameterizedLocation();
            const ParameterizedLocation endPL = adjustedRoute_->getLastParameterizedLocation();
            std::vector<AdjustedWaypointPtr> waypoints = DefaultAdjustedWaypointCreator().create(*adjustedRoute_, startPL, endPL, *this);
            waypoints.push_back(adjustedRoute_->createWaypointFromParameterizedLocation(startPL, AdjustedWaypoint::AdjustedWaypointType::Start));
            // QuickRoute quirk: the "end" waypoint is created at the start location as well.
            waypoints.push_back(adjustedRoute_->createWaypointFromParameterizedLocation(startPL, AdjustedWaypoint::AdjustedWaypointType::End));
            for (const auto& change : alphaAdjustmentChanges_)
                waypoints.push_back(adjustedRoute_->createWaypointFromParameterizedLocation(change->parameterizedLocation(),
                                                                                           AdjustedWaypoint::AdjustedWaypointType::AlphaAdjustmentChange));
            std::stable_sort(waypoints.begin(), waypoints.end(),
                             [](const AdjustedWaypointPtr& a, const AdjustedWaypointPtr& b) { return a->compareTo(*b) < 0; });
            for (int i = static_cast<int>(waypoints.size()) - 1; i >= 1; i--)
                if (waypoints[i]->parameterizedLocation() == waypoints[i - 1]->parameterizedLocation()) waypoints.erase(waypoints.begin() + i);
            std::vector<RouteLineVertex> vertices;
            double alphaAdjustment = 0.0;
            int changeIndex = -1;
            for (const auto& waypoint : waypoints) {
                while (changeIndex + 1 < static_cast<int>(alphaAdjustmentChanges_.size()) &&
                       alphaAdjustmentChanges_[changeIndex + 1]->parameterizedLocation() <= waypoint->parameterizedLocation()) {
                    changeIndex++;
                    alphaAdjustment = alphaAdjustmentChanges_[changeIndex]->alphaAdjustment();
                }
                RouteLineVertex vertex;
                vertex.location = waypoint->location();
                vertex.color = getColorFromParameterizedLocation(waypoint->parameterizedLocation(), colorCodingAttribute);
                if (secondaryColorCodingAttribute)
                    vertex.secondaryColor = getColorFromParameterizedLocation(waypoint->parameterizedLocation(), *secondaryColorCodingAttribute);
                vertex.setAlphaAdjustment(alphaAdjustment);
                vertex.parameterizedLocation = waypoint->parameterizedLocation();
                vertices.push_back(vertex);
            }
            // --- draw ---
            vertices = filterVertices(std::move(vertices));
            if (widthFactor > zoom) {
                drawJoinedRouteLine(painter, vertices, zoom, width, maskWidth, routeLineSettings->maskColor(), secondaryColorCodingAttribute.has_value());
                break;
            }
            painter.save();
            painter.setPen(Qt::NoPen);
            const int count = static_cast<int>(vertices.size());
            for (int i = 0; i < count - 1; i++) {
                if (vertices[i].parameterizedLocation.segmentIndex() != vertices[i + 1].parameterizedLocation.segmentIndex()) continue;
                const RouteLineVertex* previousVertex =
                    (i > 0 && vertices[i - 1].parameterizedLocation.segmentIndex() == vertices[i].parameterizedLocation.segmentIndex())
                        ? &vertices[i - 1]
                        : nullptr;
                const RouteLineVertex* nextVertex =
                    (i < count - 2 && vertices[i + 2].parameterizedLocation.segmentIndex() == vertices[i + 1].parameterizedLocation.segmentIndex())
                        ? &vertices[i + 2]
                        : nullptr;
                const bool split = secondaryColorCodingAttribute.has_value();
                const RouteLine routeLine(vertices[i], vertices[i + 1], previousVertex, nextVertex, width, maskWidth, zoom, split);
                const QColor maskColor = GraphicsUtil::alphaAdjustColor(routeLineSettings->maskColor(), vertices[i].alphaAdjustment);
                if (split) {
                    painter.fillPath(routeLine.leftLinePath, QBrush(GraphicsUtil::alphaAdjustColor(vertices[i].color, vertices[i].alphaAdjustment)));
                    painter.fillPath(routeLine.rightLinePath,
                                     QBrush(GraphicsUtil::alphaAdjustColor(vertices[i].secondaryColor.value(), vertices[i].alphaAdjustment)));
                } else {
                    painter.fillPath(routeLine.linePath, QBrush(GraphicsUtil::alphaAdjustColor(vertices[i].color, vertices[i].alphaAdjustment)));
                }
                if (routeLine.maskPath) painter.fillPath(*routeLine.maskPath, QBrush(maskColor));
            }
            painter.restore();
            break;
        }
        case Document::RouteDrawingMode::None: break;
    }
}

std::vector<PointD> Session::getAdjustedWaypointLocations(const std::vector<int>& legs) const {
    std::vector<PointD> list;
    const int lapCount = laps_->count();
    std::vector<bool> legSelected(static_cast<size_t>(std::max(0, lapCount - 1)), false);
    for (int i = 1; i < lapCount; i++) legSelected[i - 1] = std::find(legs.begin(), legs.end(), i - 1) != legs.end();
    // Parameterized locations where the selection toggles.
    bool inside = false;
    std::vector<ParameterizedLocation> toggles;
    for (int j = 0; j < lapCount - 1; j++) {
        if (legSelected[j] != inside) {
            toggles.push_back(route_->getParameterizedLocationFromTime((*laps_)[j]->time()).value());
            inside = !inside;
        }
    }
    if (inside) toggles.push_back(route_->getParameterizedLocationFromTime((*laps_)[lapCount - 1]->time()).value());
    size_t toggleIndex = 0;
    inside = false;
    for (const auto& waypoint : adjustedRoute_->getAllWaypoints()) {
        if ((!inside && waypoint->parameterizedLocation() >= toggles.at(toggleIndex)) ||
            (inside && waypoint->parameterizedLocation() > toggles.at(toggleIndex))) {
            inside = !inside;
            toggleIndex++;
        }
        if (inside) list.push_back(waypoint->location());
        if (toggleIndex > toggles.size() - 1) break;
    }
    return list;
}

void Session::addTimeOffset(const TimeSpan& offset) {
    route_->addTimeOffset(offset);
    laps_->addTimeOffset(offset);
    setLapTimesToRoute();
}

RoutePtr Session::createRouteAdaptedToSingleTransformationMatrix(const GeneralMatrix& /*transformationMatrix*/) const {
    // Like the original, the matrix argument is ignored.
    return createRouteAdaptedToSingleTransformationMatrix(*this);
}

RoutePtr Session::createRouteAdaptedToSingleTransformationMatrix(const Session& baseSession) const {
    const GeneralMatrix transformationMatrix = baseSession.calculateAverageTransformation()->transformationMatrix();
    const GeneralMatrix inverse = transformationMatrix.inverse();
    std::vector<RouteSegmentPtr> segments;
    for (const auto& adjustedSegment : adjustedRoute_->segments()) {
        auto segment = std::make_shared<RouteSegment>();
        for (const auto& adjustedWaypoint : adjustedSegment->waypoints()) {
            WaypointPtr waypoint = route_->createWaypointFromParameterizedLocation(adjustedWaypoint->parameterizedLocation());
            const PointD coordinate = LinearAlgebraUtil::transform(adjustedWaypoint->location(), inverse);
            waypoint->setLongLat(LongLat::deproject(coordinate, baseSession.projectionOrigin()));
            segment->waypoints().push_back(waypoint);
        }
        segments.push_back(segment);
    }
    auto route = std::make_shared<Route>(segments);
    setLapTimesToRoute(*route);
    route->setSmoothingIntervals(route_->smoothingIntervals());
    return route;
}

TransformationPtr Session::calculateAverageTransformation() const { return SessionCollection::calculateAverageTransformation({this}); }

void Session::setLapTimesToRoute() { setLapTimesToRoute(*route_); }

void Session::updateTransformationMatrices(const HandlePtr& activeHandle) {
    switch (handles_.count()) {
        case 0: return;
        case 1: {
            GeneralMatrix matrix = initialTransformationMatrix_.clone();
            const PointD projected = route_->getProjectedLocationFromParameterizedLocation(activeHandle->parameterizedLocation(), projectionOrigin_);
            const PointD transformed = LinearAlgebraUtil::transform(projected, initialTransformationMatrix_);
            const PointD offset = activeHandle->location() - transformed;
            matrix.setElement(0, 2, matrix.getElement(0, 2) + offset.x);
            matrix.setElement(1, 2, matrix.getElement(1, 2) + offset.y);
            activeHandle->setTransformationMatrix(matrix);
            return;
        }
        default: break;
    }
    const int index = handles_.indexOf(activeHandle);
    if (index > 0) {
        const HandlePtr& previous = handles_[index - 1];
        previous->setTransformationMatrix(LinearAlgebraUtil::calculateTransformationMatrix(
            route_->getProjectedLocationFromParameterizedLocation(previous->parameterizedLocation(), projectionOrigin_), previous->location(),
            route_->getProjectedLocationFromParameterizedLocation(activeHandle->parameterizedLocation(), projectionOrigin_), activeHandle->location(),
            previous->transformationMatrix(), true));
    }
    if (index < handles_.count() - 1) {
        const HandlePtr& next = handles_[index + 1];
        activeHandle->setTransformationMatrix(LinearAlgebraUtil::calculateTransformationMatrix(
            route_->getProjectedLocationFromParameterizedLocation(activeHandle->parameterizedLocation(), projectionOrigin_), activeHandle->location(),
            route_->getProjectedLocationFromParameterizedLocation(next->parameterizedLocation(), projectionOrigin_), next->location(),
            activeHandle->transformationMatrix(), true));
    }
}

int Session::getLapIndexFromParameterizedLocation(const ParameterizedLocation& pl) const {
    const DateTime time = route_->getTimeFromParameterizedLocation(pl);
    if (!laps_ || laps_->count() == 0 || time < (*laps_)[0]->time()) return 0;
    for (int i = 1; i < laps_->count() - 1; i++)
        if ((*laps_)[i]->time() >= time) return i - 1;
    return laps_->count() - 2;
}

void Session::setLapTimesToRoute(Route& r) const {
    std::vector<DateTime> lapTimes;
    for (const auto& lap : *laps_) lapTimes.push_back(lap->time().toUniversalTime());
    r.setLapTimes(lapTimes);  // sorted
}

void Session::insertIdleTime(const DateTime& time, const TimeSpan& duration) {
    if (duration.totalSeconds() < 0.0) throw Exception(QStringLiteral("The duration parameter must be positive."));
    if (time < route_->firstWaypoint()->time()) {
        addTimeOffset(duration);
    } else if (time < route_->lastWaypoint()->time()) {
        const ParameterizedLocation pl = route_->getParameterizedLocationFromTime(time).value().ceiling();
        OptPL current = pl;
        while (current) {
            const WaypointPtr& waypoint = route_->segments()[current->segmentIndex()]->waypoints()[static_cast<size_t>(current->value())];
            waypoint->setTime(waypoint->time() + duration);
            current = route_->getNextPLNode(*current, ParameterizedLocation::Direction::Forward);
        }
        const int index = static_cast<int>(pl.value()) - 1;
        if (index > 0) {
            auto& waypoints = route_->segments()[pl.segmentIndex()]->waypoints();
            WaypointPtr copy = waypoints[index - 1]->clone();
            const WaypointPtr& next = waypoints[index];
            copy->setTime(next->time().addTicks(-TimeSpan::TicksPerMillisecond));  // AddMilliseconds(-1.0)
            waypoints.insert(waypoints.begin() + index, copy);
        }
        for (const auto& lap : *laps_)
            if (lap->time() >= time) lap->setTime(lap->time() + duration);
    }
    setLapTimesToRoute();
}

}  // namespace fr
