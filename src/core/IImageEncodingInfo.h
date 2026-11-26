// Port of QuickRoute.BusinessEntities.IImageEncodingInfo.
//
// GDI+ ImageCodecInfo / EncoderParameters are replaced by a QImageWriter format name plus
// applyEncoderParams(), which configures a QImageWriter (e.g. JPEG quality).
#pragma once

#include "core/Fwd.h"

#include <QByteArray>
#include <QString>

class QImage;
class QImageWriter;
class QIODevice;

namespace fr {

class IImageEncodingInfo {
public:
    virtual ~IImageEncodingInfo() = default;

    // C# Encoder: QImageWriter format name ("jpeg", "png", "tiff").
    virtual QByteArray encoder() const = 0;
    // ImageCodecInfo.MimeType
    virtual QByteArray mimeType() const = 0;
    // C# EncoderParams: applies the encoder parameters to the writer (no-op when the original returned null).
    virtual void applyEncoderParams(QImageWriter& writer) const;

    // FastRoute: Image.Save(stream/fileName, Encoder, EncoderParams) equivalents.
    bool save(const QImage& image, QIODevice* device) const;
    bool save(const QImage& image, const QString& fileName) const;
};

}  // namespace fr
