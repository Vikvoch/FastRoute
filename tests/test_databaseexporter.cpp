// Tests of what is uploaded to the event database website (core/exporters/DatabaseExporter) and of SecretText.
#include <QtTest>

#include "core/ApplicationSettings.h"
#include "core/Document.h"
#include "core/DocumentSettings.h"
#include "core/LapCollection.h"
#include "core/Map.h"
#include "core/Route.h"
#include "core/RouteSegment.h"
#include "core/SecretText.h"
#include "core/Session.h"
#include "core/SessionCollection.h"
#include "core/Waypoint.h"
#include "core/exporters/DatabaseExporter.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QImageReader>
#include <QPainter>

#include <cmath>

using namespace fr;
using fr::exporters::DatabaseExporter;

class TestDatabaseExporter : public QObject {
    Q_OBJECT

    static QImage picture(int w, int h) {
        QImage image(w, h, QImage::Format_RGB32);
        image.fill(Qt::white);
        QPainter p(&image);
        p.fillRect(w / 4, h / 4, w / 3, h / 5, Qt::darkGreen);
        return image;
    }
    static QByteArray bytes(const QImage& image, const char* format) {
        QBuffer b;
        b.open(QIODevice::WriteOnly);
        image.save(&b, format, 90);
        return b.data();
    }
    // Ten minutes in a loop near 50 N 16 E, with a pause between two segments.
    static DocumentPtr document(const MapPtr& map) {
        std::vector<RouteSegmentPtr> segments;
        const DateTime start(2026, 5, 2, 8, 30, 0, 0, DateTimeKind::Utc);
        for (int s = 0; s < 2; s++) {
            auto segment = std::make_shared<RouteSegment>();
            for (int i = 0; i <= 30; i++) {
                const double a = (s * 31 + i) * 0.09;
                segment->waypoints().push_back(std::make_shared<Waypoint>(start.addSeconds(s * 400 + i * 10), LongLat(16.0 + 0.01 * std::cos(a), 50.0 + 0.005 * std::sin(a)),
                                                                          300.0 + i, 150.0, std::nullopt));
            }
            segments.push_back(segment);
        }
        auto route = std::make_shared<Route>(segments);
        auto laps = std::make_shared<LapCollection>();
        laps->add(std::make_shared<Lap>(start, LapType::Start));
        laps->add(std::make_shared<Lap>(start.addSeconds(100), LapType::Lap));
        laps->add(std::make_shared<Lap>(start.addSeconds(700), LapType::Stop));
        auto doc = std::make_shared<Document>(map, route, laps, std::make_shared<DocumentSettings>());
        doc->initialize();
        return doc;
    }
    static database::EventInfo event() {
        database::EventInfo e;
        e.uuid = "3f2a4c1e-1111-4222-8333-444455556666";
        e.date = QDate(2026, 5, 2);
        e.mapFile = "Les H21.jpg";
        e.routeFile = "run.fit";
        e.resultsUrl = "javascript:alert(1)";
        return e;
    }
    static DatabaseExporter::Upload create(const DocumentPtr& doc) { return DatabaseExporter((*doc->sessions())[0], doc->map(), event()).create(); }
    static const DatabaseExporter::File& file(const DatabaseExporter::Upload& u, const QString& kind) {
        return *std::find_if(u.files.begin(), u.files.end(), [&](const auto& f) { return f.kind == kind; });
    }
    // The largest distance in metres between the route's positions and where its map pixels are by the corners.
    static double largestError(const DatabaseExporter::Upload& u, const Route& route) {
        const QJsonObject georef = u.manifest["georef"].toObject();
        const QJsonArray c = georef["corners"].toArray();
        const auto corner = [&c](int i, int k) { return c[i].toArray()[k].toDouble(); };
        const QJsonArray segments = QJsonDocument::fromJson(file(u, "route").data).object()["segments"].toArray();
        double largest = 0.0;
        for (int s = 0; s < segments.size(); s++) {
            const QJsonArray x = segments[s].toObject()["x"].toArray(), y = segments[s].toObject()["y"].toArray();
            const auto& waypoints = route.segments()[static_cast<size_t>(s)]->waypoints();
            for (int i = 0; i < x.size(); i++) {
                const double px = x[i].toDouble() / georef["width"].toDouble(), py = y[i].toDouble() / georef["height"].toDouble();
                const auto at = [&](int k) {
                    return (1 - py) * ((1 - px) * corner(0, k) + px * corner(1, k)) + py * ((1 - px) * corner(3, k) + px * corner(2, k));
                };
                const LongLat real = waypoints[static_cast<size_t>(i)]->longLat();
                const double dx = (at(0) - real.longitude()) * 111320.0 * std::cos(real.latitude() * 0.0174533), dy = (at(1) - real.latitude()) * 111320.0;
                largest = std::max(largest, std::hypot(dx, dy));
            }
        }
        return largest;
    }

private slots:
    void describesEventAndRoute() {
        const DocumentPtr doc = document(std::make_shared<Map>(picture(1200, 900)));
        const auto u = create(doc);
        QCOMPARE(u.manifest["eventId"].toString(), event().uuid);
        QVERIFY(u.manifest["details"].toObject()["resultsUrl"].isNull());
        const QJsonObject stats = u.manifest["stats"].toObject();
        QCOMPARE(stats["avgHr"].toInt(), 150);
        QVERIFY(std::abs(stats["climbM"].toDouble() - 60.0) < 8.0);
        QVERIFY(stats["distanceM"].toDouble() > 2500 && stats["distanceM"].toDouble() < 4500);
        QCOMPARE(stats["durationS"].toInt(), 600);  // without the pause
        const QJsonObject route = QJsonDocument::fromJson(file(u, "route").data).object();
        QCOMPARE(route["startTime"].toString(), QStringLiteral("2026-05-02T08:30:00Z"));
        QCOMPARE(route["laps"].toArray(), QJsonArray{100});
        QCOMPARE(route["segments"].toArray().size(), 2);
        const QJsonObject second = route["segments"].toArray()[1].toObject();
        for (const char* k : {"t", "x", "y", "hr", "alt", "speed"}) QCOMPARE(second[QLatin1String(k)].toArray().size(), 31);
        QCOMPARE(second["t"].toArray()[0].toInt(), 400);
        const double speed = second["speed"].toArray()[15].toDouble();  // m/s
        QVERIFY(speed > 4.0 && speed < 8.0);
        QVERIFY(file(u, "gpx").data.contains("<trkpt"));
        QCOMPARE(file(u, "gpx").name, QStringLiteral("run.gpx"));
        const QJsonArray corners = u.manifest["georef"].toObject()["corners"].toArray();
        QVERIFY(corners[0].toArray()[1].toDouble() > corners[3].toArray()[1].toDouble());  // north is up
        QVERIFY(corners[0].toArray()[0].toDouble() < corners[1].toArray()[0].toDouble());
        const double error = largestError(u, *(*doc->sessions())[0]->route());
        QVERIFY2(error < 2.0, qPrintable(QString::number(error)));
    }

    void joinsCutRoutes() {
        const DocumentPtr first = document(std::make_shared<Map>(picture(1200, 900))), second = document(std::make_shared<Map>(picture(800, 600)));
        const DateTime start(2026, 5, 2, 8, 30, 0, 0, DateTimeKind::Utc);
        const SessionPtr a = (*first->sessions())[0], b = (*second->sessions())[0];
        const auto cut = [&](const SessionPtr& s, int seconds, CutType type) {
            const DateTime time = start.addSeconds(seconds);
            s->route()->cut(*s->route()->getParameterizedLocationFromTime(time), type);
            s->laps()->cut(time, type);
        };
        // The second map comes first in the list, as when files are named in another order.
        const std::vector<DatabaseExporter::MapSource> maps{{b, second->map(), "Les H21 2.jpg", std::nullopt, std::nullopt}, {a, first->map(), "Les H21.jpg", std::nullopt, std::nullopt}};
        QVERIFY_THROWS_EXCEPTION(fr::Exception, DatabaseExporter(maps, event()));  // not cut
        const auto one = create(document(std::make_shared<Map>(picture(1200, 900))));

        cut(a, 95, CutType::After);  // between two waypoints; the other map still has the whole route
        const auto u = DatabaseExporter(maps, event()).create();
        QStringList kinds;
        for (const auto& f : u.files) kinds << f.kind + QString::number(f.map);
        QCOMPARE(kinds, QStringList({"map0", "display0", "thumb0", "gpx0", "route0", "map1", "display1", "route1"}));
        const auto route = [](const DatabaseExporter::Upload& upload, size_t i) { return QJsonDocument::fromJson(upload.files[i].data).object(); };
        const auto times = [](const QJsonObject& r, int segment) { return r["segments"].toArray()[segment].toObject()["t"].toArray(); };
        QCOMPARE(route(u, 4)["segments"].toArray().size(), 1);
        QCOMPARE(times(route(u, 4), 0).first().toInt(), 0);
        QCOMPARE(times(route(u, 4), 0).last().toInt(), 95);
        QCOMPARE(times(route(u, 7), 0).first().toInt(), 100);
        QCOMPARE(times(route(u, 7), 1).last().toInt(), 700);
        QCOMPARE(route(u, 7)["startTime"].toString(), QStringLiteral("2026-05-02T08:30:00Z"));

        const QJsonArray extra = u.manifest["extraMaps"].toArray();
        QCOMPARE(extra.size(), 1);
        QCOMPARE(extra[0].toObject()["georef"].toObject()["width"].toInt(), 800);
        QCOMPARE(u.manifest["georef"].toObject()["width"].toInt(), 1200);
        const QJsonArray files = u.manifest["files"].toArray();
        QVERIFY(!files[0].toObject().contains("map"));
        QCOMPARE(files[5].toObject()["map"].toInt(), 1);
        QCOMPARE(files[5].toObject()["name"].toString(), QStringLiteral("Les H21 2.jpg"));
        QVERIFY(!one.manifest.contains("extraMaps") && !u.manifest["details"].toObject().contains("maps"));

        // The run counts once, as with one map, also with both cut and a small gap or overlap between the cuts.
        const auto sameRun = [&](const DatabaseExporter::Upload& upload) {
            const QJsonObject x = upload.manifest["stats"].toObject(), y = one.manifest["stats"].toObject();
            for (const char* k : {"distanceM", "durationS", "climbM", "avgHr"})
                if (std::abs(x[QLatin1String(k)].toDouble() - y[QLatin1String(k)].toDouble()) > 4.0) {
                    qWarning() << k << x << y;
                    return false;
                }
            return upload.files[3].data.count("<trkseg>") == 2;
        };
        QVERIFY(sameRun(u));
        cut(b, 85, CutType::Before);
        QVERIFY(sameRun(DatabaseExporter(maps, event()).create()));
        cut(b, 120, CutType::Before);
        const auto gap = DatabaseExporter(maps, event()).create();
        QVERIFY(sameRun(gap));
        QCOMPARE(times(route(gap, 7), 0).first().toInt(), 120);
        QVERIFY(!DatabaseExporter::hasGap(DatabaseExporter::arrange(maps)));
        cut(b, 250, CutType::Before);
        QVERIFY(DatabaseExporter::hasGap(DatabaseExporter::arrange(maps)));
    }

    void keepsTheOriginalFile() {
        const QByteArray jpeg = bytes(picture(5000, 1000), "jpeg");
        const auto u = create(document(std::make_shared<Map>(jpeg)));
        QCOMPARE(file(u, "map").data, jpeg);
        QCOMPARE(file(u, "map").contentType, QStringLiteral("image/jpeg"));
        QCOMPARE(file(u, "map").name, QStringLiteral("Les H21.jpg"));
        QCOMPARE(QImage::fromData(file(u, "display").data).size(), QSize(4096, 819));
        QCOMPARE(QImage::fromData(file(u, "thumb").data).width(), 480);
        QCOMPARE(file(u, "display").contentType, QStringLiteral("image/webp"));
        const QJsonArray files = u.manifest["files"].toArray();
        QCOMPARE(files.size(), 5);
        for (int i = 0; i < files.size(); i++) {
            const QByteArray& data = u.files[static_cast<size_t>(i)].data;
            QCOMPARE(files[i].toObject()["size"].toInteger(), data.size());
            QCOMPARE(files[i].toObject()["sha256"].toString().toLatin1(), QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex());
        }
    }

    void convertsWhatTheBrowserWouldShowDifferently() {
        // FastRoute ignores the EXIF orientation like QuickRoute, a browser does not: the file is sent without it.
        QByteArray turned = bytes(picture(600, 400), "jpeg");
        const QByteArray exif = QByteArray::fromHex("ffe1002245786966000049492a0008000000010012010300010000000600000000000000");
        turned.insert(2, exif);
        const MapPtr map = std::make_shared<Map>(turned);
        QCOMPARE(map->image().size(), QSize(600, 400));
        QBuffer original(&turned);
        QVERIFY(QImageReader(&original).transformation() != QImageIOHandler::TransformationNone);
        const auto u = create(document(map));
        QVERIFY(file(u, "map").data != turned);
        QByteArray sent = file(u, "map").data;
        QBuffer buffer(&sent);
        QImageReader reader(&buffer);
        QCOMPARE(reader.size(), QSize(600, 400));
        QCOMPARE(reader.transformation(), QImageIOHandler::TransformationNone);

        const auto bmp = create(document(std::make_shared<Map>(bytes(picture(300, 200), "bmp"))));
        QCOMPARE(file(bmp, "map").contentType, QStringLiteral("image/jpeg"));

        // An image changed after loading.
        const MapPtr rotated = std::make_shared<Map>(bytes(picture(300, 200), "png"));
        QCOMPARE(file(create(document(rotated)), "map").contentType, QStringLiteral("image/png"));
        rotated->rotateImage(900.0);
        QCOMPARE(file(create(document(rotated)), "map").contentType, QStringLiteral("image/jpeg"));
    }

    void realDocuments() {
        const QDir data(QStringLiteral(FR_TESTDATA_DIR));
        QDirIterator it(data.path(), {"*.qrt"}, QDir::Files, QDirIterator::Subdirectories);
        int tested = 0;
        while (it.hasNext()) {
            const DocumentPtr doc = Document::open(it.next());
            QVERIFY(doc);
            const auto u = create(doc);
            const double error = largestError(u, *(*doc->sessions())[0]->route());
            qInfo() << it.fileName() << file(u, "map").contentType << file(u, "map").data.size() << file(u, "display").data.size() << file(u, "thumb").data.size()
                    << "georeference error" << error << "m";
            QVERIFY(file(u, "display").data.size() < 20 * 1024 * 1024 && file(u, "thumb").data.size() < 1024 * 1024);
            tested++;
        }
        if (tested == 0) QSKIP("no testdata");
    }

    void refusesAnEventWithoutADate() {
        const DocumentPtr doc = document(std::make_shared<Map>(picture(300, 200)));
        database::EventInfo e = event();
        e.date = QDate();
        QVERIFY_THROWS_EXCEPTION(fr::Exception, DatabaseExporter((*doc->sessions())[0], doc->map(), e));
    }

#ifdef Q_OS_WIN
    void tokenIsEncryptedInTheSettings() {
        ApplicationSettings s;
        s.setDatabaseToken("obdb_secret");
        s.setDatabaseUrl("https://example.org");
        const QJsonObject o = s.toJson();
        QVERIFY(!QJsonDocument(o).toJson().contains("obdb_secret"));
        QCOMPARE(ApplicationSettings::fromJson(o)->databaseToken(), QStringLiteral("obdb_secret"));
        QCOMPARE(ApplicationSettings::fromJson(o)->databaseUrl(), QStringLiteral("https://example.org"));
        QVERIFY(secret::protect("").isEmpty() && secret::unprotect("").isEmpty() && secret::unprotect("AAAA").isEmpty());
        s.setDatabaseToken("");
        QVERIFY(s.databaseToken().isEmpty());
    }
#endif
};

QTEST_MAIN(TestDatabaseExporter)
#include "test_databaseexporter.moc"
