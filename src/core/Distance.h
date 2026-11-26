// Port of QuickRoute.BusinessEntities.Distance.
#pragma once

#include "core/DoubleUnitBase.h"

namespace fr {

class Distance : public DoubleUnitBase {
public:
    Distance() = default;
    explicit Distance(double value) : DoubleUnitBase(value) {}
};

}  // namespace fr
