// Tests of the event database folders (core/EventDatabase).
#include <QtTest>

#include "core/EventDatabase.h"

#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTimeZone>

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
        QCOMPARE(i.toJson(), expected.toJson());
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
