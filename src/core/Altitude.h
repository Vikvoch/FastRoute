// Port of QuickRoute.BusinessEntities.Altitude.
#pragma once

#include "core/DoubleUnitBase.h"

namespace fr {

class Altitude : public DoubleUnitBase {
public:
    Altitude() = default;
    explicit Altitude(double value) : DoubleUnitBase(value) {}
};

}  // namespace fr
