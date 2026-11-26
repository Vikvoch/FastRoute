// Port of QuickRoute.BusinessEntities.LineGraphPoint (a PointD with a point type).
#pragma once

#include "core/Foundation.h"
#include "core/LineGraphPointType.h"

namespace fr {

class LineGraphPoint : public PointD {
public:
    LineGraphPoint() = default;
    LineGraphPoint(double x_, double y_, LineGraphPointType type) : PointD(x_, y_), type_(type) {}
    LineGraphPointType type() const { return type_; }
    void setType(LineGraphPointType v) { type_ = v; }

private:
    LineGraphPointType type_ = LineGraphPointType::Start;
};

}  // namespace fr
