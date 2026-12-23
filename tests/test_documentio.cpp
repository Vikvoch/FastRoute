// Document I/O tests: .qrt <-> FastRoute objects, QuickRoute JPEG documents.
#include <QtTest>
#include <QImageWriter>

#include "core/AdjustedRoute.h"
#include "core/Document.h"
#include "core/DocumentSettings.h"
#include "core/Handle.h"
#include "core/Lap.h"
#include "core/LapCollection.h"
#include "core/Map.h"
#include "core/Route.h"
#include "core/RouteSegment.h"
#include "core/Session.h"
#include "core/SessionCollection.h"
#include "core/SessionInfo.h"
#include "core/SessionSettings.h"
#include "core/Waypoint.h"
#include "io/DocumentIO.h"
#include "io/JpegSegments.h"
#include "io/QuickRouteJpegExtensionData.h"

using namespace fr;

namespace {
QStringList testFiles(const QString& pattern) {
    QDir dir(QStringLiteral(FR_TESTDATA_DIR));
    QStringList r;
    for (const QString& f : dir.entryList({pattern}, QDir::Files, QDir::Name)) r << dir.filePath(f);
    QDir t4(QStringLiteral(FR_TESTDATA_DIR "/T4"));
    if (t4.exists())
        for (const QString& f : t4.entryList({pattern}, QDir::Files, QDir::Name)) r << t4.filePath(f);
    return r;
}
QByteArray readFile(const QString& p) {
    QFile f(p);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}
int waypointCount(const Session& s) {
    int n = 0;
    for (const auto& seg : s.route()->segments()) n += static_cast<int>(seg->waypoints().size());
    return n;
}

struct Expected {
    QSize map;
    int waypoints, laps, handles;
};
const QMap<QString, Expected>& expectations() {
    // Counts reported by the original QuickRoute 2.4 assemblies (.NET BinaryFormatter).
    static const QMap<QString, Expected> m = {
        {QStringLiteral("apk_original.qrt"), {QSize(6678, 4626), 376, 2, 33}},
        {QString::fromUtf8("choceň_ko-p3-2.qrt"), {QSize(1503, 1065), 3400, 2, 16}},
        {QStringLiteral("kamensky_h16c.qrt"), {QSize(2448, 3264), 4500, 2, 56}},
        {QStringLiteral("nimshausovi_1d.qrt"), {QSize(6678, 4626), 2088, 2, 37}},
    };
    return m;
}

void compareDocuments(const Document& a, const Document& b) {
    QCOMPARE(b.map()->image().size(), a.map()->image().size());
    QCOMPARE(b.map()->rawData(), a.map()->rawData());
    QCOMPARE(b.sessions()->count(), a.sessions()->count());
    QVERIFY(a.projectionOrigin().has_value() == b.projectionOrigin().has_value());
    for (int i = 0; i < a.sessions()->count(); ++i) {
        const Session& sa = *a.sessions()->at(i);
        const Session& sb = *b.sessions()->at(i);
        QCOMPARE(waypointCount(sb), waypointCount(sa));
        for (size_t s = 0; s < sa.route()->segments().size(); ++s) {
            const auto& wa = sa.route()->segments()[s]->waypoints();
            const auto& wb = sb.route()->segments()[s]->waypoints();
            for (size_t w = 0; w < wa.size(); ++w) {
                QCOMPARE(wb[w]->time().ticks(), wa[w]->time().ticks());
                QCOMPARE(wb[w]->longLat().longitude(), wa[w]->longLat().longitude());
                QCOMPARE(wb[w]->heartRate(), wa[w]->heartRate());
                QCOMPARE(wb[w]->altitude(), wa[w]->altitude());
            }
        }
        QCOMPARE(sb.laps()->count(), sa.laps()->count());
        for (int l = 0; l < sa.laps()->count(); ++l) {
            QCOMPARE(sb.laps()->at(l)->time().ticks(), sa.laps()->at(l)->time().ticks());
            QCOMPARE(sb.laps()->at(l)->lapType(), sa.laps()->at(l)->lapType());
        }
        QCOMPARE(sb.handleCollection().count(), sa.handleCollection().count());
        for (int h = 0; h < sa.handleCollection().count(); ++h) {
            const auto& ha = sa.handleCollection().at(h);
            const auto& hb = sb.handleCollection().at(h);
            QCOMPARE(hb->parameterizedLocation().value(), ha->parameterizedLocation().value());
            QCOMPARE(hb->location().x, ha->location().x);
            QCOMPARE(hb->transformationMatrix().getElement(0, 2), ha->transformationMatrix().getElement(0, 2));
            QCOMPARE(hb->type(), ha->type());
        }
        QCOMPARE(sb.settings()->routeLineSettingsCollection().size(), sa.settings()->routeLineSettingsCollection().size());
        QCOMPARE(sb.settings()->markerDrawers().size(), sa.settings()->markerDrawers().size());
        QCOMPARE(sb.settings()->circleTimeRadius(), sa.settings()->circleTimeRadius());
        QCOMPARE(sb.sessionInfo()->description(), sa.sessionInfo()->description());
    }
}
}  // namespace

class DocumentIoTests : public QObject {
    Q_OBJECT
private slots:
    void openQrtFiles() {
        const QStringList files = testFiles(QStringLiteral("*.qrt"));
        if (files.isEmpty()) QSKIP("no .qrt test data");
        for (const QString& path : files) {
            const DocumentPtr doc = Document::openFromQrt(path);
            QVERIFY2(doc, qPrintable(path));
            QVERIFY(doc->map() && !doc->map()->image().isNull());
            QVERIFY(doc->sessions()->count() >= 1);
            const SessionPtr s = doc->sessions()->at(0);
            QVERIFY(s->adjustedRoute() != nullptr);
            QVERIFY(waypointCount(*s) > 0);
            // Session.settings is shared with DocumentSettings.defaultSessionSettings in QuickRoute files.
            QVERIFY(s->settings() == doc->settings()->defaultSessionSettings());
            QVERIFY(s->settings()->routeLineSettingsCollection().count(WaypointAttribute::Speed) == 1);
            const QString name = QFileInfo(path).fileName();
            if (expectations().contains(name)) {
                const Expected e = expectations()[name];
                QCOMPARE(doc->map()->image().size(), e.map);
                QCOMPARE(waypointCount(*s), e.waypoints);
                QCOMPARE(s->laps()->count(), e.laps);
                QCOMPARE(static_cast<int>(s->handles().size()), e.handles);
            }
        }
    }

    void qrtRoundTrip() {
        const QStringList files = testFiles(QStringLiteral("*.qrt"));
        if (files.isEmpty()) QSKIP("no .qrt test data");
        const QString outDir = qEnvironmentVariable("FR_DOCIO_OUT_DIR");
        QTemporaryDir tmp;
        for (const QString& path : files) {
            const DocumentPtr a = Document::openFromQrt(path);
            const QString out = (outDir.isEmpty() ? tmp.path() : outDir) + QStringLiteral("/saved_") + QFileInfo(path).fileName();
            io::saveQrt(*a, out);
            QCOMPARE(Document::getFileFormat(out), QuickRouteFileFormat::Qrt);
            const DocumentPtr b = Document::openFromQrt(out);
            compareDocuments(*a, *b);
            QVERIFY(b->sessions()->at(0)->settings() == b->settings()->defaultSessionSettings());
        }
    }

    void openQuickRouteJpegs() {
        const QStringList files = testFiles(QStringLiteral("*.jpg"));
        if (files.isEmpty()) QSKIP("no .jpg test data");
        const QString outDir = qEnvironmentVariable("FR_DOCIO_OUT_DIR");
        QTemporaryDir tmp;
        for (const QString& path : files) {
            const QByteArray bytes = readFile(path);
            if (!bytes.contains("QuickRoute")) continue;  // an ordinary map image
            const auto rect = io::quickRouteJpegMapRect(bytes);
            QVERIFY(rect.has_value());
            QCOMPARE(Document::getFileFormat(path), QuickRouteFileFormat::Jpeg);
            const DocumentPtr doc = Document::open(path);
            QVERIFY2(doc, qPrintable(path));
            QCOMPARE(doc->fileFormat(), QuickRouteFileFormat::Jpeg);
            QCOMPARE(doc->map()->image().size(), rect->size());
            QVERIFY(doc->sessions()->count() >= 1);
            for (const auto& s : *doc->sessions()) {
                QVERIFY(s->adjustedRoute() != nullptr);
                QVERIFY(waypointCount(*s) > 0);
                QVERIFY(s->laps()->count() >= 2);
                QVERIFY(!s->handles().empty());
            }
            // The extension payload survives parse -> write byte for byte.
            const auto data = io::QuickRouteJpegExtensionData::fromJpegBytes(bytes);
            QVERIFY(data);
            QCOMPARE(data->version(), QStringLiteral("1.0.0.0"));
            QCOMPARE(data->toBytes(), io::extractQuickRouteJpegData(bytes));
            QCOMPARE(data->embedDataInImage(bytes), bytes);
            // A JPEG-opened document can be saved as .qrt and reopened.
            const QString out = (outDir.isEmpty() ? tmp.path() : outDir) + QStringLiteral("/fromjpeg_") + QFileInfo(path).completeBaseName() + ".qrt";
            io::saveQrt(*doc, out);
            const DocumentPtr back = Document::openFromQrt(out);
            compareDocuments(*doc, *back);
        }
    }

    void exportEmbedding() {
        const QStringList files = testFiles(QStringLiteral("*.qrt"));
        if (files.isEmpty()) QSKIP("no .qrt test data");
        const DocumentPtr doc = Document::openFromQrt(files.front());
        const QImage map = doc->map()->image().scaled(400, 300);
        QImage exported(map.width() + 2, map.height() + 67, QImage::Format_RGB32);
        exported.fill(Qt::black);
        QByteArray jpeg;
        {
            QBuffer buf(&jpeg);
            buf.open(QIODevice::WriteOnly);
            QImageWriter w(&buf, "jpeg");
            w.setQuality(80);
            QVERIFY(w.write(exported));
        }
        jpeg = io::setQuickRouteExportExif(jpeg, *doc, 0.8);
        const QRect mapBounds(1, 66, map.width(), map.height());
        const QByteArray out = io::embedQuickRouteExtension(jpeg, *doc, doc->sessions(), exported.rect(), mapBounds, 400.0 / doc->map()->image().width());
        QVERIFY(io::hasJfifHeader(out));
        QCOMPARE(io::quickRouteJpegMapRect(out).value(), mapBounds);
        const auto data = io::QuickRouteJpegExtensionData::fromJpegBytes(out);
        QVERIFY(data && data->sessions()->count() == doc->sessions()->count());
        QCOMPARE(waypointCount(*data->sessions()->at(0)), waypointCount(*doc->sessions()->at(0)));
    }
};

QTEST_MAIN(DocumentIoTests)
#include "test_documentio.moc"
