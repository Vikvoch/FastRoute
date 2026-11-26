#include "io/KmzReader.h"

#include "core/Foundation.h"

#include <QLocale>
#include <QXmlStreamReader>

#include <cmath>

#ifdef FR_HAVE_MINIZ
#include <miniz.h>
#endif

namespace fr::io {

namespace {

struct KmlInfo {
    QString imageFileName;
    bool hasBox = false;
    double north = 0, south = 0, east = 0, west = 0, rotation = 0;
};

// Equivalent of KmzDocument.KmlDocument.Parse (XPath //GroundOverlay[1], Icon/href, LatLonBox/*).
KmlInfo parseKml(const QByteArray& kml) {
    KmlInfo info;
    QXmlStreamReader xml(kml);
    int overlayDepth = -1;
    int depth = 0;
    QStringList path;  // element names below the GroundOverlay
    bool haveHref = false, haveBox = false, boxDone = false;
    double values[5] = {0, 0, 0, 0, 0};
    bool seen[5] = {false, false, false, false, false};
    static const char* const boxNames[5] = {"north", "south", "west", "east", "rotation"};
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement()) {
            ++depth;
            const QString name = xml.name().toString();
            if (overlayDepth < 0) {
                if (name == QLatin1String("GroundOverlay")) {
                    overlayDepth = depth;
                    path.clear();
                }
                continue;
            }
            path.push_back(name);
            if (path.size() == 2 && path[0] == QLatin1String("Icon") && path[1] == QLatin1String("href") && !haveHref) {
                info.imageFileName = xml.readElementText().trimmed();
                haveHref = true;
                path.pop_back();
                --depth;
            } else if (path.size() == 2 && path[0] == QLatin1String("LatLonBox") && !boxDone) {
                haveBox = true;
                for (int i = 0; i < 5; ++i) {
                    if (path[1] == QLatin1String(boxNames[i]) && !seen[i]) {
                        const QString text = xml.readElementText().trimmed();
                        bool ok = false;
                        values[i] = QLocale::c().toDouble(text, &ok);
                        if (!ok) throw fr::Exception(QStringLiteral("Invalid KML LatLonBox value: %1").arg(text));
                        seen[i] = true;
                        path.pop_back();
                        --depth;
                        break;
                    }
                }
            }
        } else if (xml.isEndElement()) {
            if (overlayDepth >= 0) {
                if (depth == overlayDepth) break;  // only the first GroundOverlay
                if (!path.isEmpty()) {
                    if (path.size() == 1 && path[0] == QLatin1String("LatLonBox")) boxDone = true;
                    path.pop_back();
                }
            }
            --depth;
        }
    }
    if (xml.hasError() && xml.error() != QXmlStreamReader::PrematureEndOfDocumentError)
        throw fr::Exception(QStringLiteral("Invalid KML document: %1").arg(xml.errorString()));
    if (haveBox) {
        // The original requires all five elements (NullReferenceException otherwise).
        // FastRoute: a missing rotation defaults to 0, other missing values are an error.
        for (int i = 0; i < 4; ++i)
            if (!seen[i]) throw fr::Exception(QStringLiteral("KML LatLonBox lacks <%1>").arg(QLatin1String(boxNames[i])));
        info.hasBox = true;
        info.north = values[0];
        info.south = values[1];
        info.west = values[2];
        info.east = values[3];
        info.rotation = values[4] / 180.0 * M_PI;
    }
    return info;
}

}  // namespace

bool kmzSupported() {
#ifdef FR_HAVE_MINIZ
    return true;
#else
    return false;
#endif
}

std::optional<KmzGroundOverlay> readKmzGroundOverlay(const QByteArray& kmzBytes) {
#ifdef FR_HAVE_MINIZ
    mz_zip_archive zip{};
    if (!mz_zip_reader_init_mem(&zip, kmzBytes.constData(), static_cast<size_t>(kmzBytes.size()), 0))
        throw fr::Exception(QStringLiteral("Invalid KMZ (zip) file."));
    struct Closer {
        mz_zip_archive* z;
        ~Closer() { mz_zip_reader_end(z); }
    } closer{&zip};

    auto extract = [&](mz_uint index) {
        size_t size = 0;
        void* p = mz_zip_reader_extract_to_heap(&zip, index, &size, 0);
        if (!p) throw fr::Exception(QStringLiteral("Cannot extract KMZ entry."));
        QByteArray r(static_cast<const char*>(p), static_cast<qsizetype>(size));
        mz_free(p);
        return r;
    };
    auto entryName = [&](mz_uint index) {
        mz_zip_archive_file_stat st;
        if (!mz_zip_reader_file_stat(&zip, index, &st)) return QString();
        if (st.m_is_directory) return QString();
        return QString::fromUtf8(st.m_filename);
    };

    const mz_uint count = mz_zip_reader_get_num_files(&zip);
    std::optional<KmzGroundOverlay> result;
    for (mz_uint i = 0; i < count; ++i) {
        const QString name = entryName(i);
        // Ionic.Zip: FileName == LocalFileName (no directory part) and extension ".kml" (case-sensitive).
        if (name.isEmpty() || name.contains(QLatin1Char('/')) || name.contains(QLatin1Char('\\')) || !name.endsWith(QLatin1String(".kml")))
            continue;
        const KmlInfo kml = parseKml(extract(i));
        KmzGroundOverlay o;
        o.kmlFileName = name;
        o.imageFileName = kml.imageFileName;
        o.hasLatLonBox = kml.hasBox;
        o.north = kml.north;
        o.south = kml.south;
        o.east = kml.east;
        o.west = kml.west;
        o.rotationRadians = kml.rotation;
        result = o;
        break;
    }
    if (!result) return std::nullopt;
    if (!result->imageFileName.isEmpty()) {
        for (mz_uint i = 0; i < count; ++i) {
            if (entryName(i) == result->imageFileName) {
                result->imageBytes = extract(i);
                break;
            }
        }
    }
    return result;
#else
    Q_UNUSED(kmzBytes);
    throw fr::Exception(QStringLiteral("KMZ support is not available in this build (miniz missing)."));
#endif
}

}  // namespace fr::io
