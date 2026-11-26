#include "core/ConvertUtil.h"

namespace fr {

GeneralMatrix ConvertUtil::to3x1Matrix(const PointD& pointD) {
    GeneralMatrix m(3, 1);
    m.setElement(0, 0, pointD.x);
    m.setElement(1, 0, pointD.y);
    m.setElement(2, 0, 1.0);
    return m;
}

GeneralMatrix ConvertUtil::to3x1Matrix(const LongLat& longLat) {
    GeneralMatrix m(3, 1);
    m.setElement(0, 0, longLat.longitude());
    m.setElement(1, 0, longLat.latitude());
    m.setElement(2, 0, 1.0);
    return m;
}

QPointF ConvertUtil::toPointF(const GeneralMatrix& m) {
    return QPointF(static_cast<float>(m.getElement(0, 0)), static_cast<float>(m.getElement(1, 0)));
}

PointD ConvertUtil::toPointD(const GeneralMatrix& m) { return PointD(m.getElement(0, 0), m.getElement(1, 0)); }

TimeSpan ConvertUtil::toPace(double speed) {
    if (speed != 0.0) return TimeSpan(static_cast<int64_t>(3600.0 / speed * 10000000.0));
    return TimeSpan(0);
}

double ConvertUtil::toSpeed(const TimeSpan& pace) {
    if (pace.totalSeconds() != 0.0) return 3600.0 / pace.totalSeconds();
    return 0.0;
}

}  // namespace fr
