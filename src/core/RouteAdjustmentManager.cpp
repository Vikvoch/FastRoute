#include "core/RouteAdjustmentManager.h"

#include "core/LinearAlgebraUtil.h"
#include "core/Route.h"

namespace fr {

GeneralMatrix RouteAdjustmentManager::createInitialTransformationMatrix(const Route& route, const QSize& mapSize, const LongLat& projectionOrigin) {
    const RectangleD routeRect = route.boundingProjectedRectangle(projectionOrigin);
    RectangleD target(0.125 * mapSize.width(), 0.125 * mapSize.height(), 0.75 * mapSize.width(), 0.75 * mapSize.height());
    const double routeAspect = routeRect.width() / routeRect.height();
    const double targetAspect = target.width() / target.height();
    if (!(targetAspect < routeAspect))
        target = RectangleD(target.center().x - target.height() * routeAspect / 2.0, target.top(), target.height() * routeAspect, target.height());
    else
        target = RectangleD(target.left(), target.center().y - target.width() / routeAspect / 2.0, target.width(), target.width() / routeAspect);
    return LinearAlgebraUtil::calculateTransformationMatrix(routeRect.lowerLeft(), target.upperLeft(), routeRect.upperRight(), target.lowerRight(),
                                                            GeneralMatrix(), false);
}

}  // namespace fr
