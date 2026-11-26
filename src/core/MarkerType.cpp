#include "core/MarkerType.h"

#include <iterator>

namespace fr {

static const char* const kMarkerTypeNames[] = {"Start",  "Lap",          "Stop", "MouseHover",
                                               "Handle", "ActiveHandle", "MovingActiveHandle"};

QString toString(MarkerType t) {
    const int i = static_cast<int>(t);
    if (i < 0 || i >= static_cast<int>(std::size(kMarkerTypeNames))) return QString::number(i);
    return QString::fromLatin1(kMarkerTypeNames[i]);
}

std::optional<MarkerType> markerTypeFromString(const QString& s) {
    for (int i = 0; i < static_cast<int>(std::size(kMarkerTypeNames)); i++)
        if (s == QLatin1String(kMarkerTypeNames[i])) return static_cast<MarkerType>(i);
    return std::nullopt;
}

}  // namespace fr
