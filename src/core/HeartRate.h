// Port of QuickRoute.BusinessEntities.HeartRate.
#pragma once

#include "core/DoubleUnitBase.h"

namespace fr {

class HeartRate : public DoubleUnitBase {
public:
    HeartRate() = default;
    explicit HeartRate(double value) : DoubleUnitBase(value) {}
};

}  // namespace fr
