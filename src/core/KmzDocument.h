// Port of QuickRoute.BusinessEntities.KmzDocument (a KMZ ground overlay used as map image).
#pragma once

#include "core/Fwd.h"

#include <QByteArray>
#include <QString>

namespace fr {

class KmzDocument {
public:
    // Throws fr::Exception for unreadable files or when FastRoute was built without zip support (miniz).
    explicit KmzDocument(const QString& fileName);
    // C# KmzDocument(Stream): the KMZ file bytes.
    explicit KmzDocument(const QByteArray& kmzBytes);

    // The ground overlay image file bytes (C# ImageStream); empty = C# null.
    const QByteArray& imageStream() const { return imageStream_; }
    // Never null; an empty Transformation when the KMZ has no usable ground overlay.
    const TransformationPtr& transformation() const { return transformation_; }

private:
    void calculateImageAndTransformationMatrix(const QByteArray& kmzBytes);

    QByteArray imageStream_;
    TransformationPtr transformation_;
};

}  // namespace fr
