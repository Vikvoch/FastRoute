// Port of QuickRoute.BusinessEntities.MarkerType.
#pragma once

#include <QString>

#include <optional>

namespace fr {

enum class MarkerType : int {
    Start = 0,
    Lap,
    Stop,
    MouseHover,
    Handle,
    ActiveHandle,
    MovingActiveHandle
};

QString toString(MarkerType t);  // enum member name, e.g. "MouseHover"
std::optional<MarkerType> markerTypeFromString(const QString& s);

}  // namespace fr
