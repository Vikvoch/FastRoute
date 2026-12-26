// Tests of the event database folders (core/EventDatabase).
#include <QtTest>

#include "core/EventDatabase.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTimeZone>
#include <QUuid>

using namespace fr;
using namespace fr::database;

class TestEventDatabase : public QObject {
    Q_OBJECT
    std::unique_ptr<QTemporaryDir> dir_;
    QString database_, map_, route_;

    static EventInfo info() {
        EventInfo i;
        i.date = QDate(2026, 5, 2);
        i.startTime = QDateTime(QDate(2026, 5, 2), QTime(10, 31, 5), QTimeZone::fromSecondsAheadOfUtc(7200));
        i.startPosition = LongLat(16.6845, 49.1773);
        i.name = QStringLiteral("Oblastní žebříček");
        i.location = QStringLiteral("Dešťné v Orlických horách");
        i.level = QStringLiteral("OŽ");
        i.discipline = "MD";
        i.organiser = "OK Test";
        i.region = QStringLiteral("Východočeská");
        i.mapName = QStringLiteral("Špičák");
        i.category = "H21";
        i.orisId = "9579";
        i.parentOrisId = "9500";
        i.sport = "MTBO";
        i.night = true;
        i.course = {4.9, std::nullopt, 18};
        i.result = {7, 31, 2712, 391, QString()};
        i.mapScale = 10000;
        i.contourInterval = 2.5;
        i.resultsUrl = "https://example.org/results";
        return i;
    }
    static void write(const QString& f, const QByteArray& data) {
        QFile file(f);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(data);
    }
    static QByteArray read(const QString& f) {
        QFile file(f);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }
    QStringList folders() const { return QDir(database_).entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name); }

private slots:
    void init() {
        dir_ = std::make_unique<QTemporaryDir>();
        database_ = dir_->filePath("database");
        QVERIFY(QDir().mkpath(database_));
        map_ = dir_->filePath("scan.JPG");
        route_ = dir_->filePath("Afternoon_Run.gpx");
        write(map_, "map");
        write(route_, "route");
    }

    void createsTheFolder() {
        const CreatedEvent c = createEvent(database_, info(), map_, route_);
        QCOMPARE(folders(), QStringList({QStringLiteral("2026_05_02 OŽ Dešťné v Orlických horách")}));
        QCOMPARE(QDir(c.folder).entryList(QDir::Files, QDir::Name),
                 QStringList({"Afternoon_Run.gpx", "event.json", QStringLiteral("Špičák H21.JPG")}));
        QCOMPARE(read(c.mapFile), QByteArray("map"));
        QCOMPARE(read(c.routeFile), QByteArray("route"));
        QCOMPARE(QFileInfo(c.documentFile).fileName(), QStringLiteral("Špičák H21.qrt"));
        QVERIFY(QFile::exists(map_));  // copied, not moved
        const QJsonObject o = QJsonDocument::fromJson(read(c.folder + "/event.json")).object();
        QCOMPARE(o["startTime"].toString(), QStringLiteral("2026-05-02T10:31:05+02:00"));
        const EventInfo i = EventInfo::fromJson(o);
        EventInfo expected = info();
        expected.mapFile = QStringLiteral("Špičák H21.JPG");
        expected.routeFile = "Afternoon_Run.gpx";
        QVERIFY(!QUuid(i.uuid).isNull());
        expected.uuid = i.uuid;
        QCOMPARE(i.toJson(), expected.toJson());
        QCOMPARE(o["course"].toObject(), (QJsonObject{{"lengthKm", 4.9}, {"climbM", QJsonValue()}, {"controls", 18}}));
        QCOMPARE(o["type"].toString(), QStringLiteral("race"));
        QCOMPARE(findOrisEvent(database_, info().date, "9579"), folders()[0]);
        QVERIFY(findOrisEvent(database_, info().date, "1").isEmpty());
        QVERIFY(findOrisEvent(database_, info().date, "").isEmpty());
    }

    void editsTheFile() {
        const CreatedEvent c = createEvent(database_, info(), map_, route_);
        QVERIFY(isEventFolder(c.folder));
        QVERIFY(!isEventFolder(database_) && !isEventFolder(""));
        const QString json = c.folder + "/event.json";
        QJsonObject o = QJsonDocument::fromJson(read(json)).object();
        o["note"] = "mine";  // unknown to FastRoute
        o["orisId"] = 9579;  // typed by hand as a number
        write(json, QJsonDocument(o).toJson());
        EventInfo i = readEvent(c.folder);
        QCOMPARE(i.orisId, QStringLiteral("9579"));
        i.location = "Jinde";
        saveEvent(c.folder, i);
        o["location"] = "Jinde";
        QCOMPARE(QJsonDocument::fromJson(read(json)).object(), o);
        write(json, "{broken");
        QVERIFY_THROWS_EXCEPTION(fr::Exception, readEvent(c.folder));
        QVERIFY_THROWS_EXCEPTION(fr::Exception, saveEvent(c.folder, i));
        QCOMPARE(read(json), QByteArray("{broken"));
    }

    void upgradesVersion1() {
        const CreatedEvent c = createEvent(database_, info(), map_, route_);
        const QString json = c.folder + "/event.json";
        write(json, "{\"formatVersion\": 1, \"date\": \"2025-01-02\", \"level\": \"OŽ\", \"discipline\": \"NO\", \"note\": \"mine\"}");
        EventInfo i = readEvent(c.folder);
        QVERIFY(i.uuid.isEmpty() && i.night && !i.training && i.course.isEmpty() && i.result.isEmpty());
        QCOMPARE(i.sport, QStringLiteral("OB"));
        const QString uuid = ensureUuid(c.folder);
        QVERIFY(!QUuid(uuid).isNull());
        QCOMPARE(ensureUuid(c.folder), uuid);
        i = readEvent(c.folder);
        i.discipline = "SP";  // a night sprint stays a night event
        saveEvent(c.folder, i);
        QVERIFY(readEvent(c.folder).night);
        const QJsonObject o = QJsonDocument::fromJson(read(json)).object();
        QCOMPARE(o["formatVersion"].toInt(), 2);
        QCOMPARE(o["note"].toString(), QStringLiteral("mine"));
        QCOMPARE(o["uuid"].toString(), uuid);
    }

    void linksSeveralMaps() {
        const CreatedEvent c = createEvent(database_, info(), map_, route_);
        const QString json = c.folder + "/event.json", first = QStringLiteral("Špičák H21.qrt");
        const auto contents = [&] { return QJsonDocument::fromJson(read(json)).object(); };
        QCOMPARE(contents()["formatVersion"].toInt(), 2);  // as before while there is one map
        QVERIFY(!contents().contains("maps"));
        QVERIFY(firstDocument(c.folder).isEmpty());  // not saved yet
        write(c.documentFile, "first");
        QCOMPARE(firstDocument(c.folder), first);

        const EventMap second = addMap(c.folder, first, map_);
        QCOMPARE(second.document, QStringLiteral("Špičák H21 2.qrt"));
        QCOMPARE(second.mapFile, QStringLiteral("Špičák H21 2.JPG"));
        QCOMPARE(read(c.folder + '/' + second.mapFile), QByteArray("map"));
        QCOMPARE(contents()["formatVersion"].toInt(), 3);
        // An old document from elsewhere is copied; one in the folder stays as it is.
        const QString old = dir_->filePath("old.qrt");
        write(old, "old");
        const EventMap third = addMap(c.folder, first, old);
        QCOMPARE(third.document, QStringLiteral("Špičák H21 3.qrt"));
        QVERIFY(third.mapFile.isEmpty() && QFile::exists(old));
        const QString inside = c.folder + "/mine.qrt";
        write(inside, "mine");
        QVERIFY(!isEventDocument(c.folder, "mine.qrt"));
        QCOMPARE(addMap(c.folder, first, inside).document, QStringLiteral("mine.qrt"));
        QVERIFY(isEventDocument(c.folder, "MINE.qrt") && isEventDocument(c.folder, first));
        QVERIFY_THROWS_EXCEPTION(fr::Exception, addMap(c.folder, first, inside));
        QVERIFY_THROWS_EXCEPTION(fr::Exception, addMap(c.folder, first, c.folder + "/missing/x.jpg"));

        EventInfo i = readEvent(c.folder);
        QCOMPARE(i.maps.size(), size_t(4));
        QCOMPARE(i.maps[0], (EventMap{first, QStringLiteral("Špičák H21.JPG")}));
        i.location = "Jinde";  // editing the details keeps the maps
        saveEvent(c.folder, i);
        QCOMPARE(readEvent(c.folder).maps, i.maps);

        removeMap(c.folder, 0);  // the first one stays
        QCOMPARE(readEvent(c.folder).maps.size(), size_t(4));
        for (int n = 0; n < 3; n++) removeMap(c.folder, 1);
        QVERIFY(!contents().contains("maps"));
        QVERIFY(QFile::exists(inside) && QFile::exists(c.folder + '/' + second.mapFile));
        // Not linked again: only the first one is the event's document.
        QVERIFY(isEventDocument(c.folder, first) && !isEventDocument(c.folder, "mine.qrt"));
    }

    void replacesFiles() {
        const CreatedEvent c = createEvent(database_, info(), map_, route_);
        const QString document = QFileInfo(c.documentFile).fileName(), png = dir_->filePath("scan.png"), jpg = dir_->filePath("scan.JPG");
        write(png, "png");
        write(jpg, "jpg");
        replaceMapFile(c.folder, document, png);
        QCOMPARE(readEvent(c.folder).mapFile, QStringLiteral("Špičák H21.png"));
        QCOMPARE(read(c.folder + QStringLiteral("/Špičák H21.png")), QByteArray("png"));
        QCOMPARE(read(c.mapFile), QByteArray("map"));
        replaceMapFile(c.folder, document, jpg);  // the name is taken by the first image
        QCOMPARE(readEvent(c.folder).mapFile, QStringLiteral("Špičák H21.JPG"));
        QCOMPARE(read(c.mapFile), QByteArray("jpg"));
        QCOMPARE(read(c.folder + QStringLiteral("/Špičák H21 old.JPG")), QByteArray("map"));
        write(c.documentFile, "document");
        QCOMPARE(firstDocument(c.folder), document);
        QVERIFY_THROWS_EXCEPTION(fr::Exception, replaceMapFile(c.folder, document, dir_->filePath("missing.JPG")));
        QVERIFY_THROWS_EXCEPTION(fr::Exception, replaceMapFile(c.folder, document, c.documentFile));
        QCOMPARE(read(c.mapFile), QByteArray("jpg"));

        const EventMap second = addMap(c.folder, document, png);
        replaceMapFile(c.folder, second.document, jpg);
        const EventInfo i = readEvent(c.folder);
        QCOMPARE(i.mapFile, QStringLiteral("Špičák H21.JPG"));
        QCOMPARE(i.maps[1], (EventMap{second.document, QStringLiteral("Špičák H21 2.JPG")}));

        QVERIFY(QDir(dir_->path()).mkpath("other"));
        const QString route = dir_->filePath("other/" + QFileInfo(route_).fileName());
        write(route, "new route");
        const QDateTime start(QDate(2026, 5, 2), QTime(11, 0));
        replaceRouteFile(c.folder, route, start, LongLat(16.5, 50.5));
        const EventInfo r = readEvent(c.folder);
        QVERIFY(r.routeFile != QFileInfo(c.routeFile).fileName());
        QCOMPARE(read(c.folder + '/' + r.routeFile), QByteArray("new route"));
        QVERIFY(QFile::exists(c.routeFile));
        QCOMPARE(r.startTime, start);
        const QStringList files = QDir(c.folder).entryList(QDir::Files);
        replaceRouteFile(c.folder, c.routeFile, start, std::nullopt);  // already there
        QCOMPARE(readEvent(c.folder).routeFile, QFileInfo(c.routeFile).fileName());
        QCOMPARE(QDir(c.folder).entryList(QDir::Files), files);
    }

    void createsAnEventWithSeveralMaps() {
        const QString second = dir_->filePath("b.png"), route = dir_->filePath(QStringLiteral("Špičák H21 2.png"));
        write(second, "second");
        write(route, "route");
        const CreatedEvent c = createEvent(database_, info(), map_, route, {second, map_});
        const EventInfo i = readEvent(c.folder);
        QCOMPARE(i.maps, (std::vector<EventMap>{{QStringLiteral("Špičák H21.qrt"), QStringLiteral("Špičák H21.JPG")},
                                                {QStringLiteral("Špičák H21 2.qrt"), QStringLiteral("Špičák H21 2.png")},
                                                {QStringLiteral("Špičák H21 3.qrt"), QStringLiteral("Špičák H21 3.JPG")}}));
        QCOMPARE(read(c.folder + '/' + i.maps[1].mapFile), QByteArray("second"));
        QCOMPARE(read(c.folder + '/' + i.maps[2].mapFile), QByteArray("map"));
        QCOMPARE(read(c.routeFile), QByteArray("route"));  // got another name than the second map
        QVERIFY_THROWS_EXCEPTION(fr::Exception, createEvent(database_, info(), map_, route_, QStringList(10, second)));
    }

    void readsOnlyNamesOfMaps() {
        const EventInfo i = EventInfo::fromJson({{"maps", QJsonArray{QJsonObject{{"document", "../../secret.qrt"}, {"mapFile", "C:/x/y.jpg"}}}}});
        QCOMPARE(i.maps[0].document, QStringLiteral("secret.qrt"));
        QCOMPARE(i.maps[0].mapFile, QStringLiteral("y.jpg"));
    }

    void keepsRouteAndMapNamesApart() {
        const QString route = dir_->filePath(QStringLiteral("Špičák H21.jpg"));
        write(route, "route");
        const CreatedEvent c = createEvent(database_, info(), map_, route);
        QCOMPARE(QFileInfo(c.routeFile).fileName(), QStringLiteral("Špičák H21 route.jpg"));
        QCOMPARE(read(c.mapFile), QByteArray("map"));
        QCOMPARE(read(c.routeFile), QByteArray("route"));
        QCOMPARE(readEvent(c.folder).routeFile, QStringLiteral("Špičák H21 route.jpg"));
    }

    void numbersEventsOfTheSameDay() {
        QDir(database_).mkdir("2026_05_01 E Jinde");
        QDir(database_).mkdir("2026_05_022 not a date");
        const CreatedEvent first = createEvent(database_, info(), map_, route_);
        QVERIFY(first.renamedFrom.isEmpty());
        EventInfo second = info();
        second.level = "E";
        second.location = "Jinolice";
        const FolderPlan plan = planFolder(database_, second);
        QCOMPARE(plan.folderName, QStringLiteral("2026_05_02-2 E Jinolice"));
        QCOMPARE(plan.renameTo, QStringLiteral("2026_05_02-1 OŽ Dešťné v Orlických horách"));
        // The dropped files may lie in the folder that is renamed.
        const CreatedEvent c = createEvent(database_, second, first.mapFile, first.routeFile);
        QCOMPARE(c.renamedFrom, first.folder);
        QVERIFY(QFile::exists(c.renamedTo + "/event.json"));
        QCOMPARE(read(c.mapFile), QByteArray("map"));
        second.location = "Jinolice 2";
        QCOMPARE(QFileInfo(createEvent(database_, second, map_, route_).folder).fileName(), QStringLiteral("2026_05_02-3 E Jinolice 2"));
        QCOMPARE(folders().size(), 5);
    }

    void replacesForbiddenCharacters() {
        QCOMPARE(sanitizeFileName(" a/b: c?  d... "), QStringLiteral("a-b- c- d"));
        EventInfo i = info();
        i.level = "A B";
        i.location = "Brno / Slatina.";
        i.mapName = "..\\x";
        i.category = "";
        QCOMPARE(planFolder(database_, i).folderName, QStringLiteral("2026_05_02 A_B Brno - Slatina"));
        const CreatedEvent c = createEvent(database_, i, map_, route_);
        QCOMPARE(QFileInfo(c.mapFile).fileName(), QStringLiteral("..-x.JPG"));
        QCOMPARE(QFileInfo(c.mapFile).absolutePath(), c.folder);
    }

    void undoesAFailedImport() {
        const CreatedEvent first = createEvent(database_, info(), map_, route_);
        const QStringList before = folders();
        EventInfo second = info();
        second.location = "Jinolice";
        QVERIFY_THROWS_EXCEPTION(fr::Exception, createEvent(database_, second, map_, dir_->filePath("missing.gpx")));
        QCOMPARE(folders(), before);
        QVERIFY(QFile::exists(first.mapFile));
        QVERIFY_THROWS_EXCEPTION(fr::Exception, createEvent(dir_->filePath("nowhere"), info(), map_, route_));
        QVERIFY_THROWS_EXCEPTION(fr::Exception, createEvent(QString(), info(), map_, route_));
    }

#ifdef Q_OS_WIN
    void lockedFolderIsNotRenamed() {
        const CreatedEvent first = createEvent(database_, info(), map_, route_);
        QFile open(first.mapFile);
        QVERIFY(open.open(QIODevice::ReadOnly));
        EventInfo second = info();
        second.location = "Jinolice";
        QVERIFY_THROWS_EXCEPTION(fr::Exception, createEvent(database_, second, map_, route_));
        QCOMPARE(folders().size(), 1);
        QVERIFY(QFile::exists(first.mapFile));
    }
#endif
};

QTEST_GUILESS_MAIN(TestEventDatabase)
#include "test_eventdatabase.moc"
