// Port of QuickRoute.BusinessEntities.LongLatBox (KML LatLonBox; rotation in radians).
#pragma once

#include "core/Corner.h"
#include "core/Foundation.h"

#include <map>

namespace fr {

class LongLatBox {
public:
    double north() const { return north_; }
    void setNorth(double v) { north_ = v; }
    double south() const { return south_; }
    void setSouth(double v) { south_ = v; }
    double west() const { return west_; }
    void setWest(double v) { west_ = v; }
    double east() const { return east_; }
    void setEast(double v) { east_ = v; }
    double rotation() const { return rotation_; }
    void setRotation(double v) { rotation_ = v; }

    std::map<Corner, LongLat> getRotatedBoxCornerLongLats() const;

private:
    double north_ = 0.0;
    double south_ = 0.0;
    double west_ = 0.0;
    double east_ = 0.0;
    double rotation_ = 0.0;
};

}  // namespace fr
