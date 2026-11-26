// Port of QuickRoute.BusinessEntities.LinearAlgebraUtil.
#pragma once

#include "core/AngleStyle.h"
#include "core/Foundation.h"
#include "core/GeneralMatrix.h"

#include <QPointF>

namespace fr {

class LinearAlgebraUtil {
public:
    LinearAlgebraUtil() = delete;

    static double closestDistancePointToLine(const PointD& p, const PointD& l0, const PointD& l1, double& lineParameter);
    static double distancePointToPoint(const LongLat& p0, const LongLat& p1);
    static double distancePointToPoint(const PointD& p0, const PointD& p1);
    static double distancePointToPoint(const QPointF& p0, const QPointF& p1);
    static double distancePointToPoint(const GeneralMatrix& p0, const GeneralMatrix& p1);
    static bool linesIntersect(const PointD& l0p0, const PointD& l0p1, const PointD& l1p0, const PointD& l1p1, double& parameter);
    static bool lineInfiniteLineIntersect(const PointD& l0p0, const PointD& l0p1, const PointD& l1p, const PointD& l1d, double& parameter);
    static PointD infiniteLinesIntersectionPoint(const PointD& l0p, const PointD& l0d, const PointD& l1p, const PointD& l1d);
    static double calculateSpeed(const LongLat& longLat0, const LongLat& longLat1, const DateTime& t0, const DateTime& t1);
    static double distancePointToPointLongLat(const LongLat& longLat0, const LongLat& longLat1);
    static PointD transform(const PointD& p, const GeneralMatrix& transformationMatrix);
    // Returns a copy of fallbackMatrix if the calculation fails (singular matrix etc.).
    static GeneralMatrix calculateTransformationMatrix(const PointD& p0, const PointD& q0, const PointD& p1, const PointD& q1,
                                                       const GeneralMatrix& fallbackMatrix, bool useRotation);
    static GeneralMatrix calculateTransformationMatrix(const PointD& p0, const PointD& q0, const PointD& p1, const PointD& q1,
                                                       const PointD& p2, const PointD& q2, const GeneralMatrix& fallbackMatrix);
    static PointD normalize(const PointD& vector);
    static PointD getNormalVector(const PointD& vector);
    static double getAngleR(const PointD& v);
    static double getAngleR(const PointD& v0, const PointD& v1);
    static double getAngleD(const PointD& v);
    static double getAngleD(const PointD& v0, const PointD& v1);
    static double getVectorDirectionR(const PointD& vectorStartPoint, const PointD& vectorEndPoint);
    static double dotProduct(const PointD& v0, const PointD& v1);
    static double getUnitLengthFromTransformationMatrix(const GeneralMatrix& transformationMatrix);
    static double anglifyD(double angleD);
    static double anglifyD(double degreeAngle, AngleStyle style);
    static double anglifyD(const PointD& vector, AngleStyle style);
    static double combineAnglesR(double angleR0, double angleR1);
    static double combineAnglesR(double angleR0, double weight0, double angleR1, double weight1);
    static double combineAnglesD(double angleD0, double angleD1);
    static double combineAnglesD(double angleD0, double weight0, double angleD1, double weight1);
    static double getAngleDifferenceD(double angle0, double angle1);
    static double toDegrees(double angleInRadians);
    static double toRadians(double angleInDegrees);
    static PointD createNormalizedVectorFromAngleR(double angleR);
    static PointD createNormalizedVectorFromAngleD(double angleD);
    static PointD rotate(const PointD& point, const PointD& rotationCenter, double angleInRadians);
};

}  // namespace fr
