#include "core/SessionCollection.h"

#include "core/GeneralMatrix.h"
#include "core/Handle.h"
#include "core/Route.h"
#include "core/Session.h"
#include "core/Transformation.h"

#include <algorithm>

namespace fr {

TransformationPtr SessionCollection::calculateAverageTransformation() const {
    std::vector<const Session*> sessions;
    for (const auto& s : sessions_) sessions.push_back(s.get());
    return calculateAverageTransformation(sessions);
}

TransformationPtr SessionCollection::calculateAverageTransformation(const std::vector<const Session*>& sessions) {
    const int count = static_cast<int>(sessions.size());
    LongLat projectionOrigin;
    for (const Session* session : sessions) projectionOrigin = projectionOrigin + session->projectionOrigin() / count;
    if (count == 0) return nullptr;

    // Normal equations for the parameters (a, b, c, d) of x' = a x - b y + c, y' = b x + a y + d (y flipped below),
    // each handle weighted by the route distance it represents.
    const int n = 4;
    GeneralMatrix a(n, n);
    GeneralMatrix b(n, 1);
    int handleCount = 0;
    for (const Session* session : sessions) {
        const std::vector<HandlePtr> handles = session->handles();
        const int sessionHandleCount = static_cast<int>(handles.size());
        if (sessionHandleCount < 2) continue;
        handleCount += sessionHandleCount;
        const Route& route = *session->route();
        double previousDistance = route.getAttributeFromParameterizedLocation(WaypointAttribute::Distance, route.firstPL()).value();
        for (int i = 0; i < sessionHandleCount; i++) {
            const LongLat longLat = route.getLocationFromParameterizedLocation(handles[i]->parameterizedLocation());
            const PointD p = longLat.project(projectionOrigin);
            const PointD& q = handles[i]->location();
            const double distance =
                (i != sessionHandleCount - 1)
                    ? ((route.getAttributeFromParameterizedLocation(WaypointAttribute::Distance, handles[i]->parameterizedLocation()).value() +
                        route.getAttributeFromParameterizedLocation(WaypointAttribute::Distance, handles[i + 1]->parameterizedLocation()).value()) /
                       2.0)
                    : route.getAttributeFromParameterizedLocation(WaypointAttribute::Distance, route.lastPL()).value();
            const double w = distance - previousDistance;
            previousDistance = distance;
            a(0, 0) += w * (p.x * p.x + p.y * p.y);
            a(0, 2) += w * p.x;
            a(0, 3) -= w * p.y;
            a(1, 1) += w * (p.x * p.x + p.y * p.y);
            a(1, 2) += w * p.y;
            a(1, 3) += w * p.x;
            a(2, 0) += w * p.x;
            a(2, 1) += w * p.y;
            a(2, 2) += w;
            a(3, 0) -= w * p.y;
            a(3, 1) += w * p.x;
            a(3, 3) += w;
            b(0, 0) += w * (q.x * p.x - q.y * p.y);
            b(1, 0) += w * (q.x * p.y + q.y * p.x);
            b(2, 0) += w * q.x;
            b(3, 0) += w * q.y;
        }
    }
    GeneralMatrix result(3, 3);
    switch (handleCount) {
        case 0: result = sessions[0]->initialTransformationMatrix(); break;
        case 1: result = sessions[0]->handles()[0]->transformationMatrix(); break;
        default: {
            // The original uses a QR decomposition (QRD().Solve); GeneralMatrix::solve uses LU for square matrices.
            const GeneralMatrix x = a.solve(b);
            result.setElement(0, 0, x.getElement(0, 0));
            result.setElement(0, 1, x.getElement(1, 0));
            result.setElement(0, 2, x.getElement(2, 0));
            result.setElement(1, 0, x.getElement(1, 0));
            result.setElement(1, 1, -x.getElement(0, 0));
            result.setElement(1, 2, x.getElement(3, 0));
            result.setElement(2, 0, 0.0);
            result.setElement(2, 1, 0.0);
            result.setElement(2, 2, 1.0);
            break;
        }
    }
    return std::make_shared<Transformation>(result, projectionOrigin);
}

SessionCollectionPtr SessionCollection::copy() const {
    auto collection = std::make_shared<SessionCollection>();
    for (const auto& session : sessions_) collection->add(session);
    return collection;
}

bool SessionCollection::contains(const SessionPtr& item) const { return std::find(sessions_.begin(), sessions_.end(), item) != sessions_.end(); }

bool SessionCollection::remove(const SessionPtr& item) {
    auto it = std::find(sessions_.begin(), sessions_.end(), item);
    if (it == sessions_.end()) return false;
    sessions_.erase(it);
    return true;
}

}  // namespace fr
