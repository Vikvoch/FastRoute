#include "core/JpegEncodingInfo.h"

#include <QImageWriter>

namespace fr {

void JpegEncodingInfo::applyEncoderParams(QImageWriter& writer) const {
    writer.setQuality(static_cast<int>(static_cast<long long>(100.0 * quality_)));
}

}  // namespace fr
