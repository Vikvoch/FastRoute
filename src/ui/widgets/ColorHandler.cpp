#include "ui/widgets/ColorHandler.h"

#include "core/Foundation.h"

#include <algorithm>
#include <cmath>

namespace fr::ui {

ColorHandler::ARGB ColorHandler::AHSVtoARGB(const AHSV& ahsv) {
    double r = 0.0, g = 0.0, b = 0.0;
    const double h = std::fmod(ahsv.hue / 255.0 * 360.0, 360.0);
    const double s = ahsv.saturation / 255.0;
    const double v = ahsv.value / 255.0;
    if (s == 0.0) {
        r = g = b = v;
    } else {
        const double sectorPos = h / 60.0;
        const int sectorNumber = static_cast<int>(std::floor(sectorPos));
        const double fractionalSector = sectorPos - sectorNumber;
        const double p = v * (1.0 - s);
        const double q = v * (1.0 - s * fractionalSector);
        const double t = v * (1.0 - s * (1.0 - fractionalSector));
        switch (sectorNumber) {
        case 0: r = v; g = t; b = p; break;
        case 1: r = q; g = v; b = p; break;
        case 2: r = p; g = v; b = t; break;
        case 3: r = p; g = q; b = v; break;
        case 4: r = t; g = p; b = v; break;
        case 5: r = v; g = p; b = q; break;
        default: break;
        }
    }
    return ARGB(ahsv.alpha, static_cast<int>(r * 255.0), static_cast<int>(g * 255.0), static_cast<int>(b * 255.0));
}

QColor ColorHandler::AHSVtoColor(const AHSV& ahsv) {
    const ARGB argb = AHSVtoARGB(ahsv);
    return fr::colorFromArgb(std::clamp(argb.alpha, 0, 255), std::clamp(argb.red, 0, 255), std::clamp(argb.green, 0, 255),
                             std::clamp(argb.blue, 0, 255));
}

ColorHandler::AHSV ColorHandler::ARGBtoAHSV(const ARGB& argb) {
    const double r = argb.red / 255.0;
    const double g = argb.green / 255.0;
    const double b = argb.blue / 255.0;
    const double min = std::min(std::min(r, g), b);
    const double max = std::max(std::max(r, g), b);
    const double v = max;
    const double delta = max - min;
    double s, h;
    if (max == 0.0 || delta == 0.0) {
        s = 0.0;
        h = 0.0;
    } else {
        s = delta / max;
        if (r == max) h = (g - b) / delta;
        else if (g == max) h = 2.0 + (b - r) / delta;
        else h = 4.0 + (r - g) / delta;
    }
    h *= 60.0;
    if (h < 0.0) h += 360.0;
    return AHSV(argb.alpha, static_cast<int>(h / 360.0 * 255.0), static_cast<int>(s * 255.0), static_cast<int>(v * 255.0));
}

}  // namespace fr::ui
