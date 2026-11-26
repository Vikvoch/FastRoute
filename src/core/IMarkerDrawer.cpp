#include "core/IMarkerDrawer.h"

#include "core/CircleDrawer.h"
#include "core/DiscAndCircleDrawer.h"
#include "core/DiscDrawer.h"

namespace fr {

IMarkerDrawerPtr IMarkerDrawer::fromJson(const QJsonObject& o) {
    const QString type = o.value("type").toString();
    if (type == "CircleDrawer") return CircleDrawer::fromJson(o);
    if (type == "DiscDrawer") return DiscDrawer::fromJson(o);
    if (type == "DiscAndCircleDrawer") return DiscAndCircleDrawer::fromJson(o);
    return nullptr;
}

}  // namespace fr
