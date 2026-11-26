// Placeholder implementation - replaced by the .qrt / QuickRoute JPEG worker.
#include "io/DocumentIO.h"

#include "core/Foundation.h"

namespace fr::io {

DocumentPtr openQrt(const QString& /*fileName*/) { throw fr::Exception(QStringLiteral("not implemented")); }

void saveQrt(Document& /*doc*/, const QString& /*fileName*/) { throw fr::Exception(QStringLiteral("not implemented")); }

DocumentPtr openJpeg(const QString& /*fileName*/, const DocumentSettingsPtr& /*settings*/) {
    throw fr::Exception(QStringLiteral("not implemented"));
}

std::optional<QRect> quickRouteJpegMapRect(const QByteArray& /*fileBytes*/) { throw fr::Exception(QStringLiteral("not implemented")); }

}  // namespace fr::io
