#include "core/GraphicsUtil.h"

#include "core/Foundation.h"

#include <algorithm>
#include <cmath>

namespace fr {

QColor GraphicsUtil::alphaAdjustColor(const QColor& color, double alphaAdjustment) {
    alphaAdjustment = std::max(-1.0, std::min(1.0, alphaAdjustment));
    const int a = color.alpha();
    const int alpha = !(alphaAdjustment < 0.0) ? static_cast<int>(static_cast<double>(a) + static_cast<double>(255 - a) * alphaAdjustment)
                                               : static_cast<int>((1.0 + alphaAdjustment) * static_cast<double>(a));
    return colorFromArgb(alpha, color);
}

double GraphicsUtil::combineAlphaAdjustments(double aa1, double aa2) {
    if (aa2 < 0.0) return aa1 - (aa2 + 1.0) * (aa1 + 1.0);
    return aa1 + (1.0 - aa2) * (1.0 - aa1);
}

QColor GraphicsUtil::combineColors(const std::vector<QColor>& colors) {
    int a = 0, r = 0, g = 0, b = 0;
    for (const QColor& c : colors) {
        a += c.alpha();
        r += c.red();
        g += c.green();
        b += c.blue();
    }
    const double n = static_cast<double>(colors.size());
    // Math.Round = banker's rounding
    return colorFromArgb(static_cast<int>(std::nearbyint(a / n)), static_cast<int>(std::nearbyint(r / n)),
                         static_cast<int>(std::nearbyint(g / n)), static_cast<int>(std::nearbyint(b / n)));
}

}  // namespace fr
