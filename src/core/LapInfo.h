// Port of QuickRoute.BusinessEntities.LapInfo (a lap with calculated route properties, used by the laps grid).
#pragma once

#include "core/Lap.h"

#include <memory>
#include <vector>

namespace fr::rp {
class RouteProperty;
using RoutePropertyPtr = std::shared_ptr<RouteProperty>;
}  // namespace fr::rp

namespace fr {

class LapInfo : public Lap {
public:
    using Lap::Lap;

    int number() const { return number_; }
    void setNumber(int v) { number_ = v; }
    int index() const { return index_; }
    void setIndex(int v) { index_ = v; }

    // C# indexer this[int]
    rp::RoutePropertyPtr operator[](int index) const { return properties_.at(static_cast<size_t>(index)); }

    void addProperty(const rp::RoutePropertyPtr& property) { properties_.push_back(property); }
    std::vector<rp::RoutePropertyPtr> getProperties() const { return properties_; }

    int compareProperty(const LapInfo& other, int propertyIndex) const;

    LapPtr clone() const override { return std::make_shared<LapInfo>(*this); }

private:
    std::vector<rp::RoutePropertyPtr> properties_;
    int number_ = 0;
    int index_ = 0;
};

}  // namespace fr
