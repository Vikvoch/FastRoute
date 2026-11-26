// Port of QuickRoute.BusinessEntities.Scale.
#pragma once

#include "core/Fwd.h"

#include <vector>

namespace fr {

class Scale {
public:
    const IUnitPtr& start() const { return start_; }
    void setStart(const IUnitPtr& v) { start_ = v; }
    const IUnitPtr& end() const { return end_; }
    void setEnd(const IUnitPtr& v) { end_ = v; }
    std::vector<IUnitPtr>& markers() { return markers_; }
    const std::vector<IUnitPtr>& markers() const { return markers_; }
    void setMarkers(const std::vector<IUnitPtr>& v) { markers_ = v; }

private:
    IUnitPtr start_;
    IUnitPtr end_;
    std::vector<IUnitPtr> markers_;
};

}  // namespace fr
