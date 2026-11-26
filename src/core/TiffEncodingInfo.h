// Port of QuickRoute.BusinessEntities.TiffEncodingInfo (requires Qt's qtiff image format plugin).
#pragma once

#include "core/IImageEncodingInfo.h"

namespace fr {

class TiffEncodingInfo : public IImageEncodingInfo {
public:
    QByteArray encoder() const override { return "tiff"; }
    QByteArray mimeType() const override { return "image/tiff"; }
};

}  // namespace fr
