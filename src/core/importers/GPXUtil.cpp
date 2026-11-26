#include "core/importers/GPXUtil.h"

#include "core/Foundation.h"
#include "core/importers/RouteImporterUtil.h"

#include <QFile>
#include <QXmlStreamReader>

namespace fr::importers {

GPXVersion GPXUtil::getGPXVersionFromData(const QByteArray& data) {
    QXmlStreamReader reader(data);
    while (!reader.atEnd()) {
        if (reader.readNext() == QXmlStreamReader::StartElement) {
            if (reader.name() != QLatin1String("gpx")) return GPXVersion::Unknown;
            if (reader.namespaceUri() == QLatin1String(Gpx10Namespace)) return GPXVersion::GPX10;
            if (reader.namespaceUri() == QLatin1String(Gpx11Namespace)) return GPXVersion::GPX11;
            return GPXVersion::Unknown;
        }
    }
    return GPXVersion::Unknown;
}

GPXVersion GPXUtil::getGPXVersion(const QString& fileName) { return getGPXVersionFromData(RouteImporterUtil::readAllBytes(fileName)); }

QByteArray GPXUtil::convertGPX10ToGPX11(const QByteArray& data) {
    QByteArray result = data;
    result.replace(QByteArray(Gpx10Namespace), QByteArray(Gpx11Namespace));
    return result;
}

bool GPXUtil::convertGPX10ToGPX11(const QString& sourceFileName, const QString& targetFileName) {
    const QByteArray text = RouteImporterUtil::readAllBytes(sourceFileName);
    QFile target(targetFileName);
    if (!target.open(QIODevice::WriteOnly | QIODevice::Truncate))
        throw Exception(QStringLiteral("Could not write file %1: %2").arg(targetFileName, target.errorString()));
    if (text.contains(Gpx10Namespace)) {
        target.write(convertGPX10ToGPX11(text));
        return true;
    }
    return false;
}

}  // namespace fr::importers
