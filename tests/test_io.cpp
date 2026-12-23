// File-format layer tests: NRBF (.qrt), image loading, JPEG segments / EXIF.
#include <QtTest>

#include "io/nrbf/Nrbf.h"
#include "io/nrbf/NrbfDump.h"
#include "io/nrbf/NrbfReader.h"
#include "io/nrbf/NrbfWriter.h"
#include "io/Exif.h"
#include "io/ImageLoader.h"
#include "io/JpegSegments.h"
#include "io/KmzReader.h"
#include "heic_sample.h"

#include <QBuffer>
#include <QImageWriter>
#include <QPainter>
#include <QPdfWriter>

#include <cmath>
#include <cstring>

#ifdef FR_HAVE_MINIZ
#include <miniz.h>
#endif

using namespace fr;
using namespace fr::io;

static QStringList testFiles(const QString& pattern) {
    QDir dir(QStringLiteral(FR_TESTDATA_DIR));
    QStringList r;
    for (const QString& f : dir.entryList({pattern}, QDir::Files, QDir::Name)) r << dir.filePath(f);
    return r;
}

static QByteArray readFile(const QString& path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return {};
    return f.readAll();
}

class IoTests : public QObject {
    Q_OBJECT
private slots:
    void nrbfParseQrt() {
        const QStringList files = testFiles(QStringLiteral("*.qrt"));
        if (files.isEmpty()) QSKIP("no .qrt test data");
        std::vector<nrbf::Value> roots;
        for (const QString& path : files) {
            const QByteArray bytes = readFile(path);
            QVERIFY(nrbf::hasQuickRouteHeader(bytes));
            nrbf::Value root = nrbf::readBytes(bytes);
            QVERIFY2(root.isObject(), qPrintable(path));
            QCOMPARE(root.object()->className, QStringLiteral("QuickRoute.BusinessEntities.Document"));
            QVERIFY(root.object()->getObject(QStringLiteral("map")) != nullptr);
            roots.push_back(root);
        }
        // Optional dumps for documentation work: set FR_NRBF_DUMP_DIR.
        const QString dumpDir = qEnvironmentVariable("FR_NRBF_DUMP_DIR");
        if (!dumpDir.isEmpty()) {
            QDir().mkpath(dumpDir);
            QFile schema(dumpDir + QStringLiteral("/schema.txt"));
            QVERIFY(schema.open(QIODevice::WriteOnly));
            schema.write(nrbf::dumpSchema(roots).toUtf8());
            for (size_t i = 0; i < roots.size(); ++i) {
                QFile tree(dumpDir + QStringLiteral("/tree_%1.txt").arg(QFileInfo(files[static_cast<int>(i)]).completeBaseName()));
                QVERIFY(tree.open(QIODevice::WriteOnly));
                nrbf::DumpOptions o;
                o.maxArrayItems = 3;
                tree.write(nrbf::dumpTree(roots[i], o).toUtf8());
            }
        }
    }

    void nrbfRoundTrip() {
        const QStringList files = testFiles(QStringLiteral("*.qrt"));
        if (files.isEmpty()) QSKIP("no .qrt test data");
        const QString outDir = qEnvironmentVariable("FR_NRBF_ROUNDTRIP_DIR");
        for (const QString& path : files) {
            const nrbf::Value a = nrbf::readBytes(readFile(path));
            const QByteArray written = nrbf::writeBytes(a);
            QVERIFY(nrbf::hasQuickRouteHeader(written));
            const nrbf::Value b = nrbf::readBytes(written);
            QString diff;
            QVERIFY2(nrbf::structurallyEqual(a, b, &diff), qPrintable(path + QStringLiteral(": ") + diff));
            // Writing is deterministic and idempotent.
            QCOMPARE(nrbf::writeBytes(b), written);
            if (!outDir.isEmpty()) {
                QDir().mkpath(outDir);
                QFile f(outDir + QLatin1Char('/') + QFileInfo(path).fileName());
                QVERIFY(f.open(QIODevice::WriteOnly));
                f.write(written);
            }
        }
    }

    // Rebuilds the PowerCollections OrderedBags (laps, handles) with makeOrderedBag and checks
    // that the items come back in the same order.
    void nrbfOrderedBagRebuild() {
        const QStringList files = testFiles(QStringLiteral("*.qrt"));
        if (files.isEmpty()) QSKIP("no .qrt test data");
        const QString outDir = qEnvironmentVariable("FR_NRBF_ROUNDTRIP_DIR");
        for (const QString& path : files) {
            nrbf::Value root = nrbf::readBytes(readFile(path));
            auto sessions = root.object()->getObject(QStringLiteral("sessions"))->getList(QStringLiteral("sessions"));
            QVERIFY(!sessions.empty());
            for (const auto& s : sessions) {
                auto session = s.object();
                QVERIFY(session);
                for (const auto& [collName, bagMember] : {std::pair{QStringLiteral("laps"), QStringLiteral("laps")},
                                                          std::pair{QStringLiteral("handles"), QStringLiteral("handles")}}) {
                    auto coll = session->getObject(collName);
                    QVERIFY(coll);
                    const nrbf::Value bag = coll->get(bagMember);
                    const auto items = nrbf::listItems(bag);
                    QVERIFY(!items.empty());
                    const QString itemClass = items.front().object()->className;
                    const QString itemLib = items.front().object()->libraryName;
                    const nrbf::Value rebuilt =
                        nrbf::makeOrderedBag(nrbf::TypeInfo::userClass(itemClass, itemLib), nrbf::assemblyQualifiedName(itemClass, itemLib), items);
                    // Same declared class names as the original.
                    QCOMPARE(rebuilt.object()->className, bag.object()->className);
                    QCOMPARE(rebuilt.object()->getObject(QStringLiteral("tree"))->className,
                             bag.object()->getObject(QStringLiteral("tree"))->className);
                    const auto again = nrbf::listItems(rebuilt);
                    QCOMPARE(again.size(), items.size());
                    for (size_t i = 0; i < items.size(); ++i) QVERIFY(again[i].object() == items[i].object());
                    coll->set(bagMember, rebuilt);
                }
            }
            const QByteArray written = nrbf::writeBytes(root);
            const nrbf::Value back = nrbf::readBytes(written);
            QString diff;
            QVERIFY2(nrbf::structurallyEqual(root, back, &diff), qPrintable(diff));
            if (!outDir.isEmpty()) {
                QFile f(outDir + QStringLiteral("/rebuilt_") + QFileInfo(path).fileName());
                QVERIFY(f.open(QIODevice::WriteOnly));
                f.write(written);
            }
        }
    }

    // Writes documents whose Waypoint nullable members use the "Nullable`1" declared type with
    // non-null values and sets mapReadingState (validated against .NET in a manual experiment).
    void nrbfNullableMembers() {
        const QStringList files = testFiles(QStringLiteral("*.qrt"));
        if (files.isEmpty()) QSKIP("no .qrt test data");
        const QString outDir = qEnvironmentVariable("FR_NRBF_ROUNDTRIP_DIR");
        const QString qrLib = QStringLiteral("QuickRoute.BusinessEntities, Version=2.4.0.0, Culture=neutral, PublicKeyToken=null");
        const nrbf::TypeInfo nullableDouble = nrbf::TypeInfo::systemClass(
            QStringLiteral("System.Nullable`1[%1]").arg(nrbf::assemblyQualifiedName(QStringLiteral("System.Double"), {})));
        const nrbf::TypeInfo nullableMrs = nrbf::TypeInfo::systemClass(QStringLiteral("System.Nullable`1[%1]").arg(
            nrbf::assemblyQualifiedName(QStringLiteral("QuickRoute.BusinessEntities.MapReadingState"), qrLib)));
        nrbf::Value root = nrbf::readBytes(readFile(files.front()));
        auto session = root.object()->getObject(QStringLiteral("sessions"))->getList(QStringLiteral("sessions")).front().object();
        auto segment = session->getObject(QStringLiteral("route"))->getList(QStringLiteral("segments")).front().object();
        int i = 0;
        for (const auto& w : segment->getList(QStringLiteral("waypoints"))) {
            auto wp = w.object();
            wp->set(QStringLiteral("altitude"), wp->get(QStringLiteral("altitude")), nullableDouble);
            wp->set(QStringLiteral("heartRate"), nrbf::Value::fromDouble(100 + i % 50), nullableDouble);
            wp->set(QStringLiteral("mapReadingState"),
                    i % 2 ? nrbf::makeEnum(QStringLiteral("QuickRoute.BusinessEntities.MapReadingState"), qrLib, i % 4) : nrbf::Value(),
                    nullableMrs);
            ++i;
        }
        const QByteArray written = nrbf::writeBytes(root);
        const nrbf::Value back = nrbf::readBytes(written);
        QString diff;
        QVERIFY2(nrbf::structurallyEqual(root, back, &diff), qPrintable(diff));
        auto wp1 = nrbf::listItems(nrbf::listItems(back.object()->getObject(QStringLiteral("sessions"))->get(QStringLiteral("sessions")))
                                       .front().object()->getObject(QStringLiteral("route"))->get(QStringLiteral("segments")))
                       .front().object()->getList(QStringLiteral("waypoints"))[1].object();
        QCOMPARE(wp1->getEnum(QStringLiteral("mapReadingState")), 1);
        QCOMPARE(*wp1->getNullableDouble(QStringLiteral("heartRate")), 101.0);
        if (!outDir.isEmpty()) {
            QFile f(outDir + QStringLiteral("/nullable_") + QFileInfo(files.front()).fileName());
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(written);
        }
    }

    // Streams produced by .NET itself (scratch experiments): parse, dump and round trip.
    void nrbfExtraFiles() {
        const QString dir = qEnvironmentVariable("FR_NRBF_EXTRA_DIR");
        if (dir.isEmpty()) QSKIP("FR_NRBF_EXTRA_DIR not set");
        QDir d(dir);
        for (const QString& name : d.entryList({QStringLiteral("*.bin")}, QDir::Files)) {
            const nrbf::Value v = nrbf::readBytes(readFile(d.filePath(name)));
            QFile out(d.filePath(name + QStringLiteral(".txt")));
            QVERIFY(out.open(QIODevice::WriteOnly));
            out.write(nrbf::dumpTree(v).toUtf8());
            const QByteArray w = nrbf::writeBytes(v);
            QString diff;
            QVERIFY2(nrbf::structurallyEqual(v, nrbf::readBytes(w), &diff), qPrintable(name + QStringLiteral(": ") + diff));
            QFile rt(d.filePath(name + QStringLiteral(".rt")));
            QVERIFY(rt.open(QIODevice::WriteOnly));
            rt.write(w);
        }
    }

    // ---------------------------------------------------------------------
    // Image loading
    // ---------------------------------------------------------------------
    static QImage sampleImage(int w = 64, int h = 48) {
        QImage img(w, h, QImage::Format_RGB32);
        img.fill(Qt::white);
        QPainter p(&img);
        p.fillRect(0, 0, w / 2, h / 2, Qt::red);
        p.fillRect(w / 2, h / 2, w / 2, h / 2, Qt::blue);
        return img;
    }
    static QByteArray encodeImage(const QImage& img, const char* fmt, int quality = -1) {
        QByteArray out;
        QBuffer buf(&out);
        buf.open(QIODevice::WriteOnly);
        QImageWriter w(&buf, fmt);
        if (quality >= 0) w.setQuality(quality);
        if (!w.write(img)) return {};
        return out;
    }

    void imageLoadGdiFormats() {
        const QImage img = sampleImage();
        for (const char* fmt : {"png", "jpeg", "bmp", "gif", "tiff"}) {
            const QByteArray bytes = encodeImage(img, fmt);
            if (bytes.isEmpty()) {
                qWarning("cannot encode %s with Qt - skipped", fmt);
                continue;
            }
            const LoadedImage li = loadImage(bytes, QStringLiteral("map.%1").arg(QLatin1String(fmt)));
            QCOMPARE(li.format, QString::fromLatin1(fmt));
            QCOMPARE(li.image.size(), img.size());
            QCOMPARE(li.compatibleBytes, bytes);  // GDI+ formats are stored unchanged
            QVERIFY(isGdiPlusCompatibleFormat(li.format));
        }
        // Content wins over a wrong extension.
        QCOMPARE(loadImage(encodeImage(img, "png"), QStringLiteral("x.jpg")).format, QStringLiteral("png"));
        QVERIFY_THROWS_EXCEPTION(fr::Exception, loadImage(QByteArray("not an image at all"), QStringLiteral("x.png")));
    }

    void imageLoadPdf() {
        QByteArray pdfBytes;
        {
            QBuffer buf(&pdfBytes);
            buf.open(QIODevice::WriteOnly);
            QPdfWriter w(&buf);
            w.setPageSize(QPageSize(QSizeF(100, 50), QPageSize::Millimeter));
            w.setPageMargins(QMarginsF(0, 0, 0, 0));
            w.setResolution(72);
            QPainter p(&w);
            p.fillRect(QRectF(20, 20, 40, 40), Qt::black);
            w.newPage();
            p.fillRect(QRectF(0, 0, 50, 50), Qt::green);
        }
        QCOMPARE(pdfPageCount(pdfBytes), 2);
        QCOMPARE(detectImageFormat(pdfBytes), QStringLiteral("pdf"));
        ImageLoadOptions o;
        o.pdfPage = 0;
        o.pdfDpi = 144;
        const LoadedImage li = loadImage(pdfBytes, QStringLiteral("map.pdf"), o);
        QCOMPARE(li.format, QStringLiteral("pdf"));
        // 100 x 50 mm at 144 dpi = 567 x 283 px
        QVERIFY2(std::abs(li.image.width() - 567) <= 1, qPrintable(QString::number(li.image.width())));
        QVERIFY2(std::abs(li.image.height() - 283) <= 1, qPrintable(QString::number(li.image.height())));
        QCOMPARE(QColor(li.image.pixel(li.image.width() - 2, li.image.height() - 2)), QColor(Qt::white));  // white background
        QCOMPARE(qGray(li.image.pixel(80, 80)), 0);  // black square (20..60 pt at 2 px/pt)
        QVERIFY(li.compatibleBytes.startsWith("\x89PNG"));
        o.pdfPage = 5;
        QVERIFY_THROWS_EXCEPTION(fr::Exception, loadImage(pdfBytes, QString(), o));
    }

    void imageLoadWebp() {
        const QByteArray webp = encodeImage(sampleImage(), "webp", 90);
        if (webp.isEmpty()) QSKIP("Qt WebP plugin not available");
        const LoadedImage li = loadImage(webp, QStringLiteral("map.webp"));
        QCOMPARE(li.format, QStringLiteral("webp"));
        QCOMPARE(li.image.size(), QSize(64, 48));
        QVERIFY(JpegSegments::isJpeg(li.compatibleBytes));  // lossy WebP -> JPEG q95
    }

    void imageLoadHeic() {
        qInfo() << "HEIC backend:" << heicBackend();
        // sampleImage(96, 64) with EXIF orientation 6 = rotate 90 cw (see heic_sample.h).
        const QByteArray heic(reinterpret_cast<const char*>(samples::kHeicOrientation6), sizeof(samples::kHeicOrientation6));
        QCOMPARE(detectImageFormat(heic), QStringLiteral("heic"));
        const LoadedImage li = loadImage(heic, QStringLiteral("photo.heic"));
        QCOMPARE(li.format, QStringLiteral("heic"));
        QCOMPARE(li.image.size(), QSize(64, 96));  // transform applied
        QVERIFY(JpegSegments::isJpeg(li.compatibleBytes));
        // Top-right of the rotated image is the red quadrant (top-left before rotating 90 cw).
        const QColor c = li.image.pixelColor(60, 4);
        QVERIFY2(c.red() > 180 && c.blue() < 80, qPrintable(c.name()));
        // WIC fallback (Windows HEIF extension) must give the same orientation.
        QString err;
        const QImage wic = detail::decodeWithWic(heic, true, &err);
        if (wic.isNull()) {
            qWarning() << "WIC HEIC decode unavailable:" << err;
        } else {
            QCOMPARE(wic.size(), QSize(64, 96));
            const QColor wc = wic.pixelColor(60, 4);
            QVERIFY2(wc.red() > 180 && wc.blue() < 80, qPrintable(wc.name()));
        }
    }

    void imageLoadKmz() {
#ifdef FR_HAVE_MINIZ
        const QByteArray png = encodeImage(sampleImage(), "png");
        const QByteArray kml =
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?><kml xmlns=\"http://www.opengis.net/kml/2.2\"><Folder><GroundOverlay>"
            "<name>Map</name><Icon><href>files/map.png</href></Icon><LatLonBox><north>50.1</north><south>50.0</south>"
            "<east>15.2</east><west>15.0</west><rotation>10</rotation></LatLonBox></GroundOverlay></Folder></kml>";
        mz_zip_archive zip{};
        QVERIFY(mz_zip_writer_init_heap(&zip, 0, 0));
        QVERIFY(mz_zip_writer_add_mem(&zip, "doc.kml", kml.constData(), static_cast<size_t>(kml.size()), MZ_DEFAULT_COMPRESSION));
        QVERIFY(mz_zip_writer_add_mem(&zip, "files/map.png", png.constData(), static_cast<size_t>(png.size()), MZ_DEFAULT_COMPRESSION));
        void* buf = nullptr;
        size_t size = 0;
        QVERIFY(mz_zip_writer_finalize_heap_archive(&zip, &buf, &size));
        const QByteArray kmz(static_cast<const char*>(buf), static_cast<qsizetype>(size));
        mz_zip_writer_end(&zip);
        const auto overlay = readKmzGroundOverlay(kmz);
        QVERIFY(overlay.has_value());
        QCOMPARE(overlay->imageFileName, QStringLiteral("files/map.png"));
        QCOMPARE(overlay->imageBytes, png);
        QVERIFY(overlay->hasLatLonBox);
        QCOMPARE(overlay->north, 50.1);
        QCOMPARE(overlay->west, 15.0);
        QVERIFY(std::abs(overlay->rotationRadians - 10.0 / 180.0 * M_PI) < 1e-12);
        const LoadedImage li = loadImage(kmz, QStringLiteral("map.kmz"));
        QCOMPARE(li.format, QStringLiteral("png"));
        QCOMPARE(li.compatibleBytes, png);
#else
        QSKIP("miniz not available");
#endif
    }

    void imageFilters() {
        const QStringList ext = supportedMapImageExtensions(true);
        for (const char* e : {"jpg", "jpeg", "png", "gif", "bmp", "tif", "tiff", "pdf", "webp"}) QVERIFY(ext.contains(QLatin1String(e)));
        const QString filter = mapImageFileDialogFilter();
        QVERIFY(filter.contains(QStringLiteral("*.pdf")));
        QVERIFY(filter.contains(QStringLiteral(";;")));
        QCOMPARE(netFilterToQtFilter(QStringLiteral("Kmz files (*.kmz)|*.kmz|All|*.a;*.b")), QStringLiteral("Kmz files (*.kmz);;All (*.a *.b)"));
    }

    // ---------------------------------------------------------------------
    // JPEG segments / EXIF on QuickRoute-exported JPEGs
    // ---------------------------------------------------------------------
    void jpegQuickRouteSegments() {
        const QStringList files = testFiles(QStringLiteral("*.jpg"));
        if (files.isEmpty()) QSKIP("no .jpg test data");
        const QByteArray id = quickRouteJpegIdentifier();
        for (const QString& path : files) {
            const QByteArray jpeg = readFile(path);
            if (!jpeg.contains("QuickRoute")) continue;  // an ordinary map image
            QVERIFY(hasJfifHeader(jpeg));
            auto segs = JpegSegments::parse(jpeg);
            QVERIFY(segs.has_value());
            QCOMPARE(segs->join(), jpeg);
            const auto qr = segs->findApp(0, id);
            QVERIFY2(!qr.empty(), qPrintable(path));
            QCOMPARE(qr.front(), 1);  // directly after the JFIF APP0
            const QByteArray data = segs->appData(0, id);
            QCOMPARE(extractQuickRouteJpegData(jpeg), data);
            // Payload = sequence of (tag byte, uint32 length, data); starts with Version 1.0.0.0.
            QVERIFY(data.startsWith(QByteArray("\x01\x04\x00\x00\x00\x01\x00\x00\x00", 9)));
            qsizetype pos = 0;
            QSet<int> tags;
            while (pos < data.size()) {
                QVERIFY(pos + 5 <= data.size());
                const int tag = static_cast<uchar>(data[pos]);
                quint32 len;
                std::memcpy(&len, data.constData() + pos + 1, 4);
                tags.insert(tag);
                pos += 5 + len;
            }
            QCOMPARE(pos, data.size());
            QVERIFY(tags.contains(1) && tags.contains(2) && tags.contains(3) && tags.contains(4) && tags.contains(5));
            // Re-embedding the same data reproduces the file byte for byte.
            QCOMPARE(embedQuickRouteJpegData(jpeg, data), jpeg);
            JpegSegments copy = *segs;
            copy.replaceApp(0, id, data);
            QCOMPARE(copy.join(), jpeg);
            // Stripping the data and embedding it again also reproduces the file.
            JpegSegments stripped = *segs;
            QVERIFY(stripped.removeApp(0, id) >= 1);
            QVERIFY(extractQuickRouteJpegData(stripped.join()).isEmpty());
            QCOMPARE(embedQuickRouteJpegData(stripped.join(), data), jpeg);
        }
    }

    void jpegExif() {
        const QStringList files = testFiles(QStringLiteral("*.jpg"));
        if (files.isEmpty()) QSKIP("no .jpg test data");
        for (const QString& path : files) {
            const QByteArray jpeg = readFile(path);
            if (!jpeg.contains("QuickRoute")) continue;  // an ordinary map image
            const auto exif = ExifData::fromJpeg(jpeg);
            QVERIFY(exif.has_value());
            QVERIFY(exif->bigEndian());  // GDI+ writes Motorola byte order
            QVERIFY(exif->software().value_or(QString()).startsWith(QStringLiteral("QuickRoute")));
            const int q = exif->jpegQuality().value_or(-1);
            QVERIFY(q > 0 && q <= 100);
            QCOMPARE(exif->uintValue(ExifIfd::Gps, exiftag::GpsVersionId).value_or(0), 0x202u);
            const auto ll = exif->gpsLongLat();
            QVERIFY(ll.has_value());
            QVERIFY(std::abs(ll->first) <= 180.0 && std::abs(ll->second) <= 90.0);
            // Serialise / parse round trip.
            const auto again = ExifData::parseTiff(exif->toTiff());
            QVERIFY(again.has_value());
            for (auto ifd : {ExifIfd::Ifd0, ExifIfd::Exif, ExifIfd::Gps, ExifIfd::Interop, ExifIfd::Ifd1}) {
                QCOMPARE(again->entries(ifd).size(), exif->entries(ifd).size());
                for (const auto& e : exif->entries(ifd)) {
                    const ExifEntry* f = again->find(ifd, e.tag);
                    QVERIFY(f);
                    QCOMPARE(f->data, e.data);
                    QCOMPARE(f->count, e.count);
                }
            }
            // GDI+ produced exactly this layout: our writer reproduces the original segment.
            auto segs = JpegSegments::parse(jpeg);
            const auto app1 = segs->findApp(1, QByteArray("Exif\0\0", 6));
            QCOMPARE(app1.size(), size_t(1));
            // Same layout as GDI+ (IFD0, its data, GPS IFD, its data); GDI+ only appends 2 padding bytes.
            const QByteArray origTiff = segs->segments()[static_cast<size_t>(app1.front())].payload.mid(6);
            const QByteArray ourTiff = exif->toTiff();
            QCOMPARE(ourTiff, origTiff.left(ourTiff.size()));
            QVERIFY(origTiff.size() - ourTiff.size() <= 2);
            // Modify and re-insert.
            ExifData mod = *exif;
            mod.setSoftware(QStringLiteral("FastRoute 1.0"));
            mod.setJpegQuality(95);
            mod.setGpsLongLat(-15.5, -50.25);
            const QByteArray j2 = setJpegExif(jpeg, mod);
            const auto e2 = ExifData::fromJpeg(j2);
            QVERIFY(e2.has_value());
            QCOMPARE(e2->software().value(), QStringLiteral("FastRoute 1.0"));
            QCOMPARE(e2->jpegQuality().value(), 95);
            QVERIFY(std::abs(e2->gpsLongLat()->first + 15.5) < 1e-6);
            QVERIFY(std::abs(e2->gpsLongLat()->second + 50.25) < 1e-6);
            QCOMPARE(extractQuickRouteJpegData(j2), extractQuickRouteJpegData(jpeg));
        }
        // New EXIF in a plain Qt JPEG goes after the JFIF APP0.
        const QByteArray plain = encodeImage(sampleImage(), "jpeg");
        ExifData fresh(true);
        fresh.setSoftware(QStringLiteral("x"));
        const QByteArray withExif = setJpegExif(plain, fresh);
        auto segs = JpegSegments::parse(withExif);
        QCOMPARE(segs->segments()[0].marker, uchar(0xE0));
        QCOMPARE(segs->segments()[1].marker, uchar(0xE1));
        QCOMPARE(ExifData::fromJpeg(withExif)->software().value(), QStringLiteral("x"));
    }
};

QTEST_MAIN(IoTests)
#include "test_io.moc"
