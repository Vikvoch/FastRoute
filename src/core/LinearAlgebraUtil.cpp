#include "core/LinearAlgebraUtil.h"

#include "core/ConvertUtil.h"

#include <cmath>
#include <numbers>

namespace fr {

namespace {
constexpr double Pi = std::numbers::pi;
}

double LinearAlgebraUtil::closestDistancePointToLine(const PointD& p, const PointD& l0, const PointD& l1, double& lineParameter) {
    double closestDistance = distancePointToPoint(l0, p);
    lineParameter = 0.0;
    double distance = distancePointToPoint(l1, p);
    if (distance < closestDistance) {
        closestDistance = distance;
        lineParameter = 1.0;
    }
    PointD perpendicularPoint;
    if (l0.x == l1.x)
        perpendicularPoint = PointD(p.x + 1.0, p.y);
    else if (l0.y != l1.y)
        perpendicularPoint = PointD(p.x + 1.0, p.y - (l1.x - l0.x) / (l1.y - l0.y));
    else
        perpendicularPoint = PointD(p.x, p.y + 1.0);
    double parameter;
    linesIntersect(l0, l1, p, perpendicularPoint, parameter);
    if (parameter >= 0.0 && parameter <= 1.0) {
        distance = distancePointToPoint(PointD(l0.x + parameter * (l1.x - l0.x), l0.y + parameter * (l1.y - l0.y)), p);
        if (distance < closestDistance) {
            closestDistance = distance;
            lineParameter = parameter;
        }
    }
    return closestDistance;
}

double LinearAlgebraUtil::distancePointToPoint(const LongLat& p0, const LongLat& p1) {
    return std::sqrt((p1.longitude() - p0.longitude()) * (p1.longitude() - p0.longitude()) +
                     (p1.latitude() - p0.latitude()) * (p1.latitude() - p0.latitude()));
}

double LinearAlgebraUtil::distancePointToPoint(const PointD& p0, const PointD& p1) {
    return std::sqrt((p1.x - p0.x) * (p1.x - p0.x) + (p1.y - p0.y) * (p1.y - p0.y));
}

double LinearAlgebraUtil::distancePointToPoint(const QPointF& p0, const QPointF& p1) {
    // System.Drawing.PointF holds floats.
    const float dx = static_cast<float>(p1.x()) - static_cast<float>(p0.x());
    const float dy = static_cast<float>(p1.y()) - static_cast<float>(p0.y());
    return std::sqrt(static_cast<double>(dx * dx + dy * dy));
}

double LinearAlgebraUtil::distancePointToPoint(const GeneralMatrix& p0, const GeneralMatrix& p1) {
    if (p0.columnDimension() != 1 || p1.columnDimension() != 1 || p0.rowDimension() != p1.rowDimension())
        throw Exception(QStringLiteral("The matrices should have one column and equal number of rows."));
    double sum = 0.0;
    for (int i = 0; i < p0.rowDimension(); i++) {
        const double d = p1.getElement(i, 0) - p0.getElement(i, 0);
        sum += d * d;
    }
    return std::sqrt(sum);
}

bool LinearAlgebraUtil::linesIntersect(const PointD& l0p0, const PointD& l0p1, const PointD& l1p0, const PointD& l1p1, double& parameter) {
    parameter = 0.0;
    if ((l0p0.x == l0p1.x && l0p0.y == l0p1.y) || (l1p0.x == l1p1.x && l1p0.y == l1p1.y)) return false;
    if (l0p1.x == l0p0.x && l1p1.x == l1p0.x) return false;  // both vertical
    if ((l0p1.x != l0p0.x || l1p1.x == l1p0.x) && (l0p1.x == l0p0.x || l1p1.x != l1p0.x) &&
        (l0p1.y - l0p0.y) / (l0p1.x - l0p0.x) == (l1p1.y - l1p0.y) / (l1p1.x - l1p0.x))
        return false;  // parallel
    const double t1 = ((l0p0.x - l1p0.x) * (l0p1.y - l0p0.y) + (l1p0.y - l0p0.y) * (l0p1.x - l0p0.x)) /
                      ((l1p1.x - l1p0.x) * (l0p1.y - l0p0.y) - (l1p1.y - l1p0.y) * (l0p1.x - l0p0.x));
    const double t0 = (l0p1.x != l0p0.x) ? ((l1p0.x - l0p0.x + t1 * (l1p1.x - l1p0.x)) / (l0p1.x - l0p0.x))
                                         : ((l1p0.y - l0p0.y + t1 * (l1p1.y - l1p0.y)) / (l0p1.y - l0p0.y));
    parameter = t0;
    if (t0 >= 0.0 && t0 <= 1.0 && t1 >= 0.0) return t1 <= 1.0;
    return false;
}

bool LinearAlgebraUtil::lineInfiniteLineIntersect(const PointD& l0p0, const PointD& l0p1, const PointD& l1p, const PointD& l1d,
                                                  double& parameter) {
    parameter = 0.0;
    const PointD l1p1 = l1p + normalize(l1d);
    if (l0p0.x == l0p1.x && l0p0.y == l0p1.y) return false;
    if (l0p1.x == l0p0.x && l1p1.x == l1p.x) return false;
    if ((l0p1.x != l0p0.x || l1p1.x == l1p.x) && (l0p1.x == l0p0.x || l1p1.x != l1p.x) &&
        (l0p1.y - l0p0.y) / (l0p1.x - l0p0.x) == (l1p1.y - l1p.y) / (l1p1.x - l1p.x))
        return false;
    const double t1 = ((l0p0.x - l1p.x) * (l0p1.y - l0p0.y) + (l1p.y - l0p0.y) * (l0p1.x - l0p0.x)) /
                      ((l1p1.x - l1p.x) * (l0p1.y - l0p0.y) - (l1p1.y - l1p.y) * (l0p1.x - l0p0.x));
    const double t0 = (l0p1.x != l0p0.x) ? ((l1p.x - l0p0.x + t1 * (l1p1.x - l1p.x)) / (l0p1.x - l0p0.x))
                                         : ((l1p.y - l0p0.y + t1 * (l1p1.y - l1p.y)) / (l0p1.y - l0p0.y));
    parameter = t0;
    if (t0 >= 0.0) return t0 <= 1.0;
    return false;
}

PointD LinearAlgebraUtil::infiniteLinesIntersectionPoint(const PointD& l0p, const PointD& l0d, const PointD& l1p, const PointD& l1d) {
    const PointD l0p1 = l0p + normalize(l0d);
    const PointD l1p1 = l1p + normalize(l1d);
    if (l0p1.x == l0p.x && l1p1.x == l1p.x) return l0p;
    if ((l0p1.x != l0p.x || l1p1.x == l1p.x) && (l0p1.x == l0p.x || l1p1.x != l1p.x) &&
        (l0p1.y - l0p.y) / (l0p1.x - l0p.x) == (l1p1.y - l1p.y) / (l1p1.x - l1p.x))
        return l0p;
    const double t = ((l0p.x - l1p.x) * (l0p1.y - l0p.y) + (l1p.y - l0p.y) * (l0p1.x - l0p.x)) /
                     ((l1p1.x - l1p.x) * (l0p1.y - l0p.y) - (l1p1.y - l1p.y) * (l0p1.x - l0p.x));
    return l1p + t * l1d;
}

double LinearAlgebraUtil::calculateSpeed(const LongLat& longLat0, const LongLat& longLat1, const DateTime& t0, const DateTime& t1) {
    const double distance = distancePointToPointLongLat(longLat0, longLat1);
    return distance / t1.subtract(t0).totalSeconds();
}

double LinearAlgebraUtil::distancePointToPointLongLat(const LongLat& longLat0, const LongLat& longLat1) {
    const double sinLat0 = std::sin(Pi / 2.0 + longLat0.latitude() / 180.0 * Pi);
    const double cosLat0 = std::cos(Pi / 2.0 + longLat0.latitude() / 180.0 * Pi);
    const double sinLon0 = std::sin(longLat0.longitude() / 180.0 * Pi);
    const double cosLon0 = std::cos(longLat0.longitude() / 180.0 * Pi);
    const double sinLat1 = std::sin(Pi / 2.0 + longLat1.latitude() / 180.0 * Pi);
    const double cosLat1 = std::cos(Pi / 2.0 + longLat1.latitude() / 180.0 * Pi);
    const double sinLon1 = std::sin(longLat1.longitude() / 180.0 * Pi);
    const double cosLon1 = std::cos(longLat1.longitude() / 180.0 * Pi);
    GeneralMatrix p0(3, 1);
    p0.setElement(0, 0, 6378200.0 * sinLat0 * cosLon0);
    p0.setElement(1, 0, 6378200.0 * sinLat0 * sinLon0);
    p0.setElement(2, 0, 6378200.0 * cosLat0);
    GeneralMatrix p1(3, 1);
    p1.setElement(0, 0, 6378200.0 * sinLat1 * cosLon1);
    p1.setElement(1, 0, 6378200.0 * sinLat1 * sinLon1);
    p1.setElement(2, 0, 6378200.0 * cosLat1);
    return distancePointToPoint(p0, p1);
}

PointD LinearAlgebraUtil::transform(const PointD& p, const GeneralMatrix& transformationMatrix) {
    return ConvertUtil::toPointD(transformationMatrix * ConvertUtil::to3x1Matrix(p));
}

GeneralMatrix LinearAlgebraUtil::calculateTransformationMatrix(const PointD& p0, const PointD& q0, const PointD& p1, const PointD& q1,
                                                               const GeneralMatrix& fallbackMatrix, bool useRotation) {
    try {
        if (useRotation) {
            const double angle = getAngleR(p1 - p0, PointD(q1.x, -q1.y) - PointD(q0.x, -q0.y));
            const double qDistance = distancePointToPoint(q0, q1);
            const double pDistance = distancePointToPoint(p0, p1);
            const double scale = (pDistance == 0.0) ? 0.0 : (qDistance / pDistance);
            const double cosAngle = std::cos(angle);
            const double sinAngle = std::sin(angle);
            GeneralMatrix translateToOrigin(3, 3);
            translateToOrigin.setElement(0, 0, 1.0);
            translateToOrigin.setElement(0, 2, -p0.x);
            translateToOrigin.setElement(1, 1, 1.0);
            translateToOrigin.setElement(1, 2, -p0.y);
            translateToOrigin.setElement(2, 2, 1.0);
            GeneralMatrix rotation(3, 3);
            rotation.setElement(0, 0, cosAngle);
            rotation.setElement(0, 1, -sinAngle);
            rotation.setElement(1, 0, sinAngle);
            rotation.setElement(1, 1, cosAngle);
            rotation.setElement(2, 2, 1.0);
            GeneralMatrix scaling(3, 3);
            scaling.setElement(0, 0, scale);
            scaling.setElement(1, 1, -scale);
            scaling.setElement(2, 2, 1.0);
            GeneralMatrix translateToTarget(3, 3);
            translateToTarget.setElement(0, 0, 1.0);
            translateToTarget.setElement(0, 2, q0.x);
            translateToTarget.setElement(1, 1, 1.0);
            translateToTarget.setElement(1, 2, q0.y);
            translateToTarget.setElement(2, 2, 1.0);
            return translateToTarget * scaling * rotation * translateToOrigin;
        }
        GeneralMatrix ax(2, 2);
        ax.setElement(0, 0, p0.x);
        ax.setElement(0, 1, 1.0);
        ax.setElement(1, 0, p1.x);
        ax.setElement(1, 1, 1.0);
        GeneralMatrix bx(2, 1);
        bx.setElement(0, 0, q0.x);
        bx.setElement(1, 0, q1.x);
        const GeneralMatrix solutionX = ax.inverse() * bx;
        GeneralMatrix ay(2, 2);
        ay.setElement(0, 0, p0.y);
        ay.setElement(0, 1, 1.0);
        ay.setElement(1, 0, p1.y);
        ay.setElement(1, 1, 1.0);
        GeneralMatrix by(2, 1);
        by.setElement(0, 0, q0.y);
        by.setElement(1, 0, q1.y);
        const GeneralMatrix solutionY = ay.inverse() * by;
        GeneralMatrix result(3, 3);
        result.setElement(0, 0, solutionX.getElement(0, 0));
        result.setElement(0, 2, solutionX.getElement(1, 0));
        result.setElement(1, 1, solutionY.getElement(0, 0));
        result.setElement(1, 2, solutionY.getElement(1, 0));
        result.setElement(2, 2, 1.0);
        return result;
    } catch (const std::exception&) {
        return fallbackMatrix.clone();
    }
}

GeneralMatrix LinearAlgebraUtil::calculateTransformationMatrix(const PointD& p0, const PointD& q0, const PointD& p1, const PointD& q1,
                                                               const PointD& p2, const PointD& q2, const GeneralMatrix& fallbackMatrix) {
    try {
        GeneralMatrix a(3, 3);
        a.setElement(0, 0, p0.x);
        a.setElement(0, 1, p0.y);
        a.setElement(0, 2, 1.0);
        a.setElement(1, 0, p1.x);
        a.setElement(1, 1, p1.y);
        a.setElement(1, 2, 1.0);
        a.setElement(2, 0, p2.x);
        a.setElement(2, 1, p2.y);
        a.setElement(2, 2, 1.0);
        GeneralMatrix bx(3, 1);
        bx.setElement(0, 0, q0.x);
        bx.setElement(1, 0, q1.x);
        bx.setElement(2, 0, q2.x);
        const GeneralMatrix rowX = a.inverse() * bx;
        GeneralMatrix by(3, 1);
        by.setElement(0, 0, q0.y);
        by.setElement(1, 0, q1.y);
        by.setElement(2, 0, q2.y);
        const GeneralMatrix rowY = a.inverse() * by;
        GeneralMatrix ones(3, 1);
        ones.setElement(0, 0, 1.0);
        ones.setElement(1, 0, 1.0);
        ones.setElement(2, 0, 1.0);
        const GeneralMatrix rowW = a.inverse() * ones;
        GeneralMatrix result(3, 3);
        for (int j = 0; j < 3; j++) {
            result.setElement(0, j, rowX.getElement(j, 0));
            result.setElement(1, j, rowY.getElement(j, 0));
            result.setElement(2, j, rowW.getElement(j, 0));
        }
        return result;
    } catch (const std::exception&) {
        return fallbackMatrix.clone();
    }
}

PointD LinearAlgebraUtil::normalize(const PointD& vector) {
    if (vector.x == 0.0 && vector.y == 0.0) return PointD(0.0, 0.0);
    const double length = std::sqrt(vector.x * vector.x + vector.y * vector.y);
    return PointD(vector.x / length, vector.y / length);
}

PointD LinearAlgebraUtil::getNormalVector(const PointD& vector) {
    if (vector.x == 0.0 && vector.y == 0.0) return PointD(0.0, 0.0);
    const PointD n = normalize(vector);
    return PointD(-n.y, n.x);
}

double LinearAlgebraUtil::getAngleR(const PointD& v) {
    const PointD n = normalize(v);
    double dot = dotProduct(n, PointD(1.0, 0.0));
    if (dot > 1.0)
        dot = 1.0;
    else if (dot < -1.0)
        dot = -1.0;
    double angle = !(v.y < 0.0) ? std::acos(dot) : (Pi * 2.0 - std::acos(dot));
    if (angle > Pi) angle -= Pi * 2.0;
    return angle;
}

double LinearAlgebraUtil::getAngleR(const PointD& v0, const PointD& v1) {
    const double angle0 = getAngleR(v0);
    const double angle1 = getAngleR(v1) + Pi * 2.0;
    double difference = std::fmod(angle1 - angle0, Pi * 2.0);  // C# '%' on doubles
    if (difference > Pi) difference -= Pi * 2.0;
    return difference;
}

double LinearAlgebraUtil::getAngleD(const PointD& v) { return toDegrees(getAngleR(v)); }

double LinearAlgebraUtil::getAngleD(const PointD& v0, const PointD& v1) { return toDegrees(getAngleR(v0, v1)); }

double LinearAlgebraUtil::getVectorDirectionR(const PointD& vectorStartPoint, const PointD& vectorEndPoint) {
    return std::fmod(getAngleR(vectorEndPoint - vectorStartPoint) + Pi, Pi * 2.0) - Pi;
}

double LinearAlgebraUtil::dotProduct(const PointD& v0, const PointD& v1) { return v0.x * v1.x + v0.y * v1.y; }

double LinearAlgebraUtil::getUnitLengthFromTransformationMatrix(const GeneralMatrix& transformationMatrix) {
    const double a = transformationMatrix.getElement(0, 0);
    const double b = transformationMatrix.getElement(1, 0);
    return std::sqrt(a * a + b * b);
}

double LinearAlgebraUtil::anglifyD(double angleD) { return anglifyD(angleD, AngleStyle::E180CCW); }

double LinearAlgebraUtil::anglifyD(double degreeAngle, AngleStyle style) {
    if (style == AngleStyle::E180CCW) {
        degreeAngle = std::fmod(degreeAngle, 360.0);
        if (degreeAngle < -180.0)
            degreeAngle += 360.0;
        else if (degreeAngle >= 180.0)
            degreeAngle -= 360.0;
    } else {
        degreeAngle = anglifyD(degreeAngle, AngleStyle::E180CCW);
        degreeAngle = 90.0 - degreeAngle;
        if (degreeAngle < 0.0) degreeAngle += 360.0;
    }
    return degreeAngle;
}

double LinearAlgebraUtil::anglifyD(const PointD& vector, AngleStyle style) { return anglifyD(toDegrees(getAngleR(vector)), style); }

double LinearAlgebraUtil::combineAnglesR(double angleR0, double angleR1) { return combineAnglesR(angleR0, 0.5, angleR1, 0.5); }

double LinearAlgebraUtil::combineAnglesR(double angleR0, double weight0, double angleR1, double weight1) {
    const PointD v0 = weight0 * PointD(std::cos(angleR0), std::sin(angleR0));
    const PointD v1 = weight1 * PointD(std::cos(angleR1), std::sin(angleR1));
    return getAngleR(v0 + v1);
}

double LinearAlgebraUtil::combineAnglesD(double angleD0, double angleD1) { return combineAnglesD(angleD0, 0.5, angleD1, 0.5); }

double LinearAlgebraUtil::combineAnglesD(double angleD0, double weight0, double angleD1, double weight1) {
    const PointD v0 = weight0 * PointD(std::cos(toRadians(angleD0)), std::sin(toRadians(angleD0)));
    const PointD v1 = weight1 * PointD(std::cos(toRadians(angleD1)), std::sin(toRadians(angleD1)));
    return toDegrees(getAngleR(v0 + v1));
}

double LinearAlgebraUtil::getAngleDifferenceD(double angle0, double angle1) {
    double difference = angle0 - angle1;
    if (difference >= 180.0)
        difference = 360.0 - difference;
    else if (difference < -180.0)
        difference += 360.0;
    return difference;
}

double LinearAlgebraUtil::toDegrees(double angleInRadians) { return angleInRadians * 180.0 / Pi; }

double LinearAlgebraUtil::toRadians(double angleInDegrees) { return angleInDegrees * Pi / 180.0; }

PointD LinearAlgebraUtil::createNormalizedVectorFromAngleR(double angleR) { return PointD(std::cos(angleR), std::sin(angleR)); }

PointD LinearAlgebraUtil::createNormalizedVectorFromAngleD(double angleD) { return createNormalizedVectorFromAngleR(toRadians(angleD)); }

PointD LinearAlgebraUtil::rotate(const PointD& point, const PointD& rotationCenter, double angleInRadians) {
    // GeneralMatrix(double[] vals, int m) takes column-packed values.
    const std::vector<double> translateBack{1.0, 0.0, 0.0, 0.0, 1.0, 0.0, rotationCenter.x, rotationCenter.y, 1.0};
    const std::vector<double> rotation{std::cos(angleInRadians), -std::sin(angleInRadians), 0.0, std::sin(angleInRadians),
                                       std::cos(angleInRadians), 0.0, 0.0, 0.0, 1.0};
    const std::vector<double> translateToOrigin{1.0, 0.0, 0.0, 0.0, 1.0, 0.0, -rotationCenter.x, -rotationCenter.y, 1.0};
    const GeneralMatrix m = GeneralMatrix(translateBack, 3) * GeneralMatrix(rotation, 3);
    const GeneralMatrix result = m * GeneralMatrix(translateToOrigin, 3) * ConvertUtil::to3x1Matrix(point);
    return PointD(result.getElement(0, 0), result.getElement(1, 0));
}

}  // namespace fr
