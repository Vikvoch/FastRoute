// Port of QuickRoute.BusinessEntities.GraphicsUtil.
#pragma once

#include <QColor>

#include <vector>

namespace fr {

class GraphicsUtil {
public:
    GraphicsUtil() = delete;

    static QColor alphaAdjustColor(const QColor& color, double alphaAdjustment);
    static double combineAlphaAdjustments(double aa1, double aa2);
    static QColor combineColors(const std::vector<QColor>& colors);
};

}  // namespace fr
