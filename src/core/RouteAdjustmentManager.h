// Port of QuickRoute.BusinessEntities.RouteAdjustmentManager.
#pragma once

#include "core/Foundation.h"
#include "core/Fwd.h"
#include "core/GeneralMatrix.h"

#include <QSize>

namespace fr {

class RouteAdjustmentManager {
public:
    RouteAdjustmentManager() = delete;
    static GeneralMatrix createInitialTransformationMatrix(const Route& route, const QSize& mapSize, const LongLat& projectionOrigin);
};

}  // namespace fr
