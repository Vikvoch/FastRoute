// Port of QuickRoute.BusinessEntities.PngEncodingInfo.
#pragma once

#include "core/IImageEncodingInfo.h"

namespace fr {

class PngEncodingInfo : public IImageEncodingInfo {
public:
    QByteArray encoder() const override { return "png"; }
    QByteArray mimeType() const override { return "image/png"; }
};

}  // namespace fr
