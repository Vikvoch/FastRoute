#include "core/LongLatBox.h"

#include "core/LinearAlgebraUtil.h"

namespace fr {

std::map<Corner, LongLat> LongLatBox::getRotatedBoxCornerLongLats() const {
    const double angle = 0.0 - rotation_;
    std::map<Corner, LongLat> corners;
    corners[Corner::NorthEast] = LongLat(east_, north_);
    corners[Corner::NorthWest] = LongLat(west_, north_);
    corners[Corner::SouthWest] = LongLat(west_, south_);
    corners[Corner::SouthEast] = LongLat(east_, south_);
    const LongLat center((east_ + west_) / 2.0, (north_ + south_) / 2.0);
    const PointD rotationCenter = center.project(center);
    std::map<Corner, LongLat> result;
    for (Corner c : {Corner::NorthWest, Corner::NorthEast, Corner::SouthWest, Corner::SouthEast}) {
        const PointD projected = corners[c].project(center);
        const PointD rotated = LinearAlgebraUtil::rotate(projected, rotationCenter, angle);
        result[c] = LongLat::deproject(rotated, center);
    }
    return result;
}

}  // namespace fr
