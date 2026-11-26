// Port of QuickRoute.BusinessEntities.IMarkerDrawer.
#pragma once

#include "core/Foundation.h"
#include "core/Fwd.h"

#include <QJsonObject>

class QPainter;

namespace fr {

class IMarkerDrawer {
public:
    virtual ~IMarkerDrawer() = default;

    // Draws the marker centred at p (canvas coordinates); sizes are multiplied by zoom. Antialiased.
    virtual void draw(QPainter& g, const PointD& p, double zoom) const = 0;

    // FastRoute: deep copy (C# used BinaryFormatter round-trips) and JSON persistence.
    virtual IMarkerDrawerPtr copy() const = 0;
    // Contains a "type" member ("CircleDrawer", "DiscDrawer" or "DiscAndCircleDrawer").
    virtual QJsonObject toJson() const = 0;
    // Returns nullptr for unknown/invalid JSON.
    static IMarkerDrawerPtr fromJson(const QJsonObject& o);
};

}  // namespace fr
