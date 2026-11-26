#include "core/Transformation.h"

#include "core/LinearAlgebraUtil.h"
#include "core/LongLatBox.h"

namespace fr {

Transformation::Transformation(const LongLatBox& longLatBox, const QSize& imageSize) {
    projectionOrigin_ = LongLat((longLatBox.east() + longLatBox.west()) / 2.0, (longLatBox.north() + longLatBox.south()) / 2.0);
    const std::map<Corner, LongLat> corners = longLatBox.getRotatedBoxCornerLongLats();
    const PointD northWest = corners.at(Corner::NorthWest).project(projectionOrigin_);
    const PointD southEast = corners.at(Corner::SouthEast).project(projectionOrigin_);
    transformationMatrix_ = LinearAlgebraUtil::calculateTransformationMatrix(
        northWest, PointD(0.0, 0.0), southEast, PointD(imageSize.width() - 1, imageSize.height() - 1), GeneralMatrix(), true);
}

}  // namespace fr
