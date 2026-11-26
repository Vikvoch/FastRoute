// Port of QuickRoute.BusinessEntities.Transformation.
#pragma once

#include "core/Foundation.h"
#include "core/Fwd.h"
#include "core/GeneralMatrix.h"

#include <QSize>

namespace fr {

class Transformation {
public:
    Transformation() = default;
    Transformation(const LongLatBox& longLatBox, const QSize& imageSize);
    Transformation(const GeneralMatrix& transformationMatrix, const LongLat& projectionOrigin)
        : transformationMatrix_(transformationMatrix), projectionOrigin_(projectionOrigin) {}

    const GeneralMatrix& transformationMatrix() const { return transformationMatrix_; }  // isNull() = C# null
    void setTransformationMatrix(const GeneralMatrix& v) { transformationMatrix_ = v; }
    const LongLat& projectionOrigin() const { return projectionOrigin_; }
    void setProjectionOrigin(const LongLat& v) { projectionOrigin_ = v; }

private:
    GeneralMatrix transformationMatrix_;
    LongLat projectionOrigin_;
};

}  // namespace fr
