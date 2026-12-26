// Port of QuickRoute.BusinessEntities.Session (a route + laps + adjustment handles on a map).
#pragma once

#include "core/AlphaAdjustmentChange.h"
#include "core/CutType.h"
#include "core/Document.h"
#include "core/Foundation.h"
#include "core/Fwd.h"
#include "core/GeneralMatrix.h"
#include "core/HandleCollection.h"

#include <QColor>
#include <QSize>

#include <optional>
#include <vector>

class QPainter;

namespace fr {

class Session {
public:
    // For deserializers (fields are set through the setters; call initialize() afterwards).
    Session();
    Session(const RoutePtr& route, const LapCollectionPtr& laps, const QSize& mapSize, const SessionSettingsPtr& settings);
    // initialTransformationMatrix.isNull() means "calculate from the route" (C# null).
    Session(const RoutePtr& route, const LapCollectionPtr& laps, const QSize& mapSize, const GeneralMatrix& initialTransformationMatrix,
            const SessionSettingsPtr& settings);
    Session(const RoutePtr& route, const LapCollectionPtr& laps, const QSize& mapSize, const GeneralMatrix& initialTransformationMatrix,
            const std::optional<LongLat>& projectionOrigin, const SessionSettingsPtr& settings);

    // Never null (a new SessionInfo is returned if none is set, like the original).
    SessionInfoPtr sessionInfo() const;
    void setSessionInfo(const SessionInfoPtr& v) { sessionInfo_ = v; }
    const RoutePtr& route() const { return route_; }
    void setRoute(const RoutePtr& v) { route_ = v; }
    const LongLat& projectionOrigin() const { return projectionOrigin_; }
    void setProjectionOrigin(const LongLat& v) { projectionOrigin_ = v; }
    const AdjustedRoutePtr& adjustedRoute() const { return adjustedRoute_; }
    const LapCollectionPtr& laps() const { return laps_; }
    void setLaps(const LapCollectionPtr& v) { laps_ = v; }
    // Only the handles of type Handle::HandleType::Handle.
    std::vector<HandlePtr> handles() const;
    HandlePtr startHandle() const;
    HandlePtr endHandle() const;
    const SessionSettingsPtr& settings() const { return settings_; }
    // Also sets the route's smoothing intervals (which recalculates the waypoint attributes).
    void setSettings(const SessionSettingsPtr& v);
    // Empty = C# null. The setter sorts the list.
    const std::vector<AlphaAdjustmentChangePtr>& alphaAdjustmentChanges() const { return alphaAdjustmentChanges_; }
    void setAlphaAdjustmentChanges(const std::vector<AlphaAdjustmentChangePtr>& v);
    const GeneralMatrix& initialTransformationMatrix() const { return initialTransformationMatrix_; }
    void setInitialTransformationMatrix(const GeneralMatrix& v) { initialTransformationMatrix_ = v; }

    // FastRoute: raw access to the private handle collection and settings field, for (de)serializers.
    HandleCollection& handleCollection() { return handles_; }
    const HandleCollection& handleCollection() const { return handles_; }
    void setSettingsRaw(const SessionSettingsPtr& v) { settings_ = v; }

    void initialize(bool routeChanged);
    void updateHandle(const HandlePtr& h);
    void createAdjustedRoute();
    QColor getColorFromParameterizedLocation(const ParameterizedLocation& pl, WaypointAttribute colorCodingAttribute) const;
    GeneralMatrix getTransformationMatrixFromParameterizedLocation(const ParameterizedLocation& parameterizedLocation) const;
    double getPixelScale() const;
    void addHandle(const HandlePtr& h);
    bool removeHandle(const HandlePtr& h);
    int indexOfHandle(const HandlePtr& h) const;
    bool containsHandle(const HandlePtr& h) const;
    HandleCollection::CutHandlesDataPtr cutHandles(const ParameterizedLocation& parameterizedLocation, CutType cutType);
    void unCutHandles(const HandleCollection::CutHandlesData& cutHandlesData);
    double getLapDirectionFromParameterizedLocation(const ParameterizedLocation& pl) const;
    // sessionSettings may be null (the session's own settings are used then).
    // FastRoute: lineZoom scales the width of the line instead of zoom, for a line that does not get thin with the map.
    void drawRoute(double zoom, QPainter& painter, Document::RouteDrawingMode mode, WaypointAttribute colorCodingAttribute,
                   std::optional<WaypointAttribute> secondaryColorCodingAttribute, const SessionSettingsPtr& sessionSettings,
                   std::optional<double> lineZoom = std::nullopt) const;
    std::vector<PointD> getAdjustedWaypointLocations(const std::vector<int>& legs) const;
    void addTimeOffset(const TimeSpan& offset);
    RoutePtr createRouteAdaptedToSingleTransformationMatrix(const GeneralMatrix& transformationMatrix) const;
    RoutePtr createRouteAdaptedToSingleTransformationMatrix(const Session& baseSession) const;
    TransformationPtr calculateAverageTransformation() const;
    void setLapTimesToRoute();
    void insertIdleTime(const DateTime& time, const TimeSpan& duration);

private:
    void updateTransformationMatrices(const HandlePtr& activeHandle);
    int getLapIndexFromParameterizedLocation(const ParameterizedLocation& pl) const;
    void setLapTimesToRoute(Route& r) const;

    SessionInfoPtr sessionInfo_;
    RoutePtr route_;
    LongLat projectionOrigin_;
    GeneralMatrix initialTransformationMatrix_;
    AdjustedRoutePtr adjustedRoute_;                                                 // non-serialized
    std::vector<AlphaAdjustmentChangePtr> alphaAdjustmentChanges_;  // non-serialized
    LapCollectionPtr laps_;
    HandleCollection handles_;
    SessionSettingsPtr settings_;
};

}  // namespace fr
