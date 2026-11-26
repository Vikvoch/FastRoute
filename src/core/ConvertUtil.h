// Port of QuickRoute.BusinessEntities.ConvertUtil.
#pragma once

#include "core/Foundation.h"
#include "core/GeneralMatrix.h"

#include <QPointF>

namespace fr {

class ConvertUtil {
public:
    ConvertUtil() = delete;

    static GeneralMatrix to3x1Matrix(const PointD& pointD);
    static GeneralMatrix to3x1Matrix(const LongLat& longLat);
    static QPointF toPointF(const GeneralMatrix& matrix3x1);  // components rounded to float like System.Drawing.PointF
    static PointD toPointD(const GeneralMatrix& matrix3x1);
    static TimeSpan toPace(double speed);
    static double toSpeed(const TimeSpan& pace);
};

}  // namespace fr
