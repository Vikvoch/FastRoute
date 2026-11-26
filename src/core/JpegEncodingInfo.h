// Port of QuickRoute.BusinessEntities.JpegEncodingInfo.
#pragma once

#include "core/IImageEncodingInfo.h"

namespace fr {

class JpegEncodingInfo : public IImageEncodingInfo {
public:
    explicit JpegEncodingInfo(double quality) : quality_(quality) {}

    QByteArray encoder() const override { return "jpeg"; }
    QByteArray mimeType() const override { return "image/jpeg"; }
    // Encoder.Quality = (long)(100.0 * quality)
    void applyEncoderParams(QImageWriter& writer) const override;

    double quality() const { return quality_; }

private:
    double quality_;
};

}  // namespace fr
