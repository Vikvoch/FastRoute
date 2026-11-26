// Port of QuickRoute.BusinessEntities.Exporters.KmlReplayTail.
#pragma once

#include "core/Foundation.h"
#include "core/exporters/KmlLineStyle.h"

#include <optional>

namespace fr::exporters {

class KmlReplayTail;
using KmlReplayTailPtr = std::shared_ptr<KmlReplayTail>;

class KmlReplayTail {
public:
    const std::optional<TimeSpan>& startVisible() const { return startVisible_; }
    void setStartVisible(const std::optional<TimeSpan>& v) { startVisible_ = v; }
    const std::optional<TimeSpan>& endVisible() const { return endVisible_; }
    void setEndVisible(const std::optional<TimeSpan>& v) { endVisible_ = v; }
    const KmlLineStylePtr& routeLineStyle() const { return routeLineStyle_; }  // may be null
    void setRouteLineStyle(const KmlLineStylePtr& v) { routeLineStyle_ = v; }

    KmlReplayTailPtr clone() const {
        auto t = std::make_shared<KmlReplayTail>();
        t->startVisible_ = startVisible_;
        t->endVisible_ = endVisible_;
        if (routeLineStyle_) t->routeLineStyle_ = routeLineStyle_->clone();
        return t;
    }

    QJsonObject toJson() const;
    static KmlReplayTailPtr fromJson(const QJsonObject& o);

private:
    std::optional<TimeSpan> startVisible_;
    std::optional<TimeSpan> endVisible_;
    KmlLineStylePtr routeLineStyle_;
};

}  // namespace fr::exporters
