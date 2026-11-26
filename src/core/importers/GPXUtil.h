// Port of QuickRoute.BusinessEntities.Importers.GPX.GPXUtil and GPXVersion.
#pragma once

#include <QByteArray>
#include <QString>

namespace fr::importers {

enum class GPXVersion : int { GPX10 = 0, GPX11, Unknown };

class GPXUtil {
public:
    static constexpr const char* Gpx10Namespace = "http://www.topografix.com/GPX/1/0";
    static constexpr const char* Gpx11Namespace = "http://www.topografix.com/GPX/1/1";

    // Determined from the namespace of the root <gpx> element.
    static GPXVersion getGPXVersion(const QString& fileName);
    // FastRoute: same as getGPXVersion, for data already in memory.
    static GPXVersion getGPXVersionFromData(const QByteArray& data);
    // Replaces the GPX 1.0 namespace with the GPX 1.1 namespace. Returns false (and writes nothing useful) if the
    // source does not contain the GPX 1.0 namespace.
    static bool convertGPX10ToGPX11(const QString& sourceFileName, const QString& targetFileName);
    // FastRoute: in-memory variant of convertGPX10ToGPX11.
    static QByteArray convertGPX10ToGPX11(const QByteArray& data);
};

}  // namespace fr::importers
