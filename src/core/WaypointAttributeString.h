// Port of QuickRoute.BusinessEntities.WaypointAttributeString (value type: attribute + localized name and unit).
#pragma once

#include "core/Foundation.h"

#include <optional>

namespace fr {

class WaypointAttributeString {
public:
    explicit WaypointAttributeString(std::optional<WaypointAttribute> waypointAttribute = std::nullopt);

    std::optional<WaypointAttribute> waypointAttribute() const { return waypointAttribute_; }
    void setWaypointAttribute(std::optional<WaypointAttribute> v) { waypointAttribute_ = v; }
    const QString& name() const { return name_; }
    const QString& unit() const { return unit_; }
    QString toString() const { return name_; }

private:
    std::optional<WaypointAttribute> waypointAttribute_;
    QString name_;
    QString unit_;
};

}  // namespace fr
