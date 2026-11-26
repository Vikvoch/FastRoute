#include "core/IImageEncodingInfo.h"

#include <QImage>
#include <QImageWriter>

namespace fr {

void IImageEncodingInfo::applyEncoderParams(QImageWriter&) const {}

bool IImageEncodingInfo::save(const QImage& image, QIODevice* device) const {
    QImageWriter writer(device, encoder());
    applyEncoderParams(writer);
    return writer.write(image);
}

bool IImageEncodingInfo::save(const QImage& image, const QString& fileName) const {
    QImageWriter writer(fileName, encoder());
    applyEncoderParams(writer);
    return writer.write(image);
}

}  // namespace fr
