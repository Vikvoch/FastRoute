// Tests of the ORIS reply parsing and event matching (core/OrisEvents).
#include <QtTest>

#include "core/OrisEvents.h"

using namespace fr;
using namespace fr::oris;

namespace {
// Built like the real replies: strings nearly everywhere, "0" for a missing position, [] for a missing object.
QString eventJson(const QString& id, const QString& lat, const QString& lon, const QString& extra = QString()) {
    return QStringLiteral("\"Event_%1\": {\"ID\": \"%1\", \"Name\": \"Race %1\", \"Date\": \"2026-05-01\", \"Place\": \"Jinolice\","
                          " \"GPSLat\": \"%2\", \"GPSLon\": \"%3\", \"Org1\": {\"ID\": \"145\", \"Abbr\": \"SJC\", \"Name\": \"Sportcentrum\"},"
                          " \"Org2\": [], \"Level\": {\"ID\": \"4\", \"ShortName\": \"OŽ\"}, \"Discipline\": {\"ID\": \"2\", \"ShortName\": \"MD\"},"
                          " \"Region\": \"VČ, JE\", \"Regions\": {\"Region_JE\": {\"ID\": \"JE\", \"Name\": \"Ještědská\"}, \"Region_VČ\": {\"ID\": \"VČ\", \"Name\": \"Východočeská\"}}%4}")
        .arg(id, lat, lon, extra);
}
QByteArray list(const QStringList& events) {
    return (QStringLiteral("{\"Method\": \"getEventList\", \"Status\": \"OK\", \"Data\": {") + events.join(',') + "}}").toUtf8();
}
QStringList ids(const std::vector<Event>& events) {
    QStringList r;
    for (const Event& e : events) r << e.id;
    return r;
}
Event at(const QString& id, double metresNorth, const QTime& start = QTime()) {
    Event e;
    e.id = id;
    e.position = LongLat(16.0, 50.0 + metresNorth / 111320.0);
    e.startTime = start;
    return e;
}
const LongLat kStart(16.0, 50.0);
}  // namespace

class TestOris : public QObject {
    Q_OBJECT
private slots:
    void parsesList() {
        const auto r = parseEventList(list({eventJson("1", "50.5", "15.25"), eventJson("2", "0", "0", ", \"ParentID\": \"9\", \"Cancelled\": \"1\""),
                                            eventJson("3", "50", "15", ", \"ParentID\": 0, \"Org2\": {\"Name\": \"OK Dva\"}")}));
        QVERIFY(r);
        QCOMPARE(ids(*r), QStringList({"1", "2", "3"}));
        const Event& e = (*r)[0];
        QCOMPARE(e.name, QStringLiteral("Race 1"));
        QCOMPARE(e.date, QDate(2026, 5, 1));
        QCOMPARE(e.place, QStringLiteral("Jinolice"));
        QCOMPARE(e.level, QStringLiteral("OŽ"));
        QCOMPARE(e.discipline, QStringLiteral("MD"));
        QCOMPARE(e.organiser, QStringLiteral("Sportcentrum"));
        QCOMPARE(e.region, QStringLiteral("Ještědská, Východočeská"));
        QCOMPARE(eventUrl("9581"), QStringLiteral("https://oris.ceskyorientak.cz/Zavod?id=9581"));
        QVERIFY(eventUrl("").isEmpty() && eventUrl("1\"><b>").isEmpty());
        QCOMPARE(e.position->latitude(), 50.5);
        QCOMPARE(e.position->longitude(), 15.25);
        QVERIFY(!e.cancelled);
        QVERIFY(!(*r)[1].position);
        QVERIFY((*r)[1].cancelled);
        QCOMPARE((*r)[1].parentId, QStringLiteral("9"));
        QVERIFY((*r)[2].parentId.isEmpty());
    }

    void emptyAndInvalidLists() {
        const auto empty = parseEventList("{\"Status\": \"OK\", \"Data\": []}");
        QVERIFY(empty && empty->empty());
        QVERIFY(!parseEventList("<html>"));
        QVERIFY(!parseEventList(""));
        QVERIFY(!parseEventList("{\"Status\": \"Error\", \"Data\": []}"));
    }

    void parsesEvent() {
        const auto e = parseEvent("{\"Status\": \"OK\", \"Data\": {\"ID\": \"7\", \"ParentID\": null, \"Map\": \"Map 26, 1:10000\", \"StartTime\": \"10:00\","
                                  " \"Classes\": {\"Class_1\": {\"Name\": \"H21A\"}, \"Class_2\": {\"Name\": \"D10\"}}}}");
        QVERIFY(e);
        QCOMPARE(e->startTime, QTime(10, 0));
        QCOMPARE(e->classes, QStringList({"D10", "H21A"}));
        QCOMPARE(shortMapName(e->map), QStringLiteral("Map 26"));
        QVERIFY(!parseEvent("{\"Status\": \"OK\", \"Data\": []}"));
    }

    void stagesUseTheParentPosition() {
        auto events = *parseEventList(list({eventJson("1", "0", "0", ", \"ParentID\": \"9\""), eventJson("2", "0", "0", ", \"ParentID\": \"8\""), eventJson("9", "50", "16")}));
        QCOMPARE(missingParentIds(events), QStringList({"8"}));
        inheritParentPositions(events);
        rankEvents(events, kStart);
        QCOMPARE(ids(events), QStringList({"1", "2"}));  // the parent is hidden
        QVERIFY(*events[0].distance < 1.0);
        QVERIFY(!events[1].distance);
    }

    void ranksByDistance() {
        std::vector<Event> events{at("far", 9000), at("near", 300), at("cancelled", 10), Event()};
        events[2].cancelled = true;
        events[3].id = "unknown";
        rankEvents(events, kStart);
        QCOMPARE(ids(events), QStringList({"near", "far", "unknown"}));
        QVERIFY(std::abs(*events[0].distance - 300.0) < 5.0);
        QCOMPARE(bestMatch(events, QTime(12, 0)), 0);
        QVERIFY(sameVenueIds(events).isEmpty());

        std::vector<Event> tooFar{at("a", 10500)};
        rankEvents(tooFar, kStart);
        QCOMPARE(bestMatch(tooFar, QTime(12, 0)), -1);
        QCOMPARE(bestMatch({}, QTime(12, 0)), -1);
    }

    void twoRacesInOneDay() {
        std::vector<Event> events{at("morning", 100, QTime(10, 0)), at("afternoon", 200, QTime(15, 0)), at("elsewhere", 4000, QTime(10, 30))};
        rankEvents(events, kStart);
        QCOMPARE(sameVenueIds(events), QStringList({"morning", "afternoon"}));
        QCOMPARE(bestMatch(events, QTime(10, 40)), 0);
        QCOMPARE(bestMatch(events, QTime(14, 50)), 1);  // started a little early
        QCOMPARE(bestMatch(events, QTime(9, 0)), 0);
        QCOMPARE(bestMatch(events, QTime()), 0);
    }

    void splitsMapFileNames() {
        const auto s = splitMapFileName("Slatina  nopb", {"H21", "NOPB"}, "");
        QVERIFY(s);
        QCOMPARE(s->first, QStringLiteral("Slatina"));
        QCOMPARE(s->second, QStringLiteral("NOPB"));
        QVERIFY(!splitMapFileName("NOPB", {"NOPB"}, ""));
        QVERIFY(!splitMapFileName("SlatinaNOPB", {"NOPB"}, ""));
        QVERIFY(!splitMapFileName("Slatina NOPB", {}, ""));
        QCOMPARE(splitMapFileName("Les H 21", {"21", "H 21"}, "")->first, QStringLiteral("Les"));
        // The category need not be an ORIS class.
        QCOMPARE(splitMapFileName("Slatina NOPB", {"H21"}, "Slatina")->second, QStringLiteral("NOPB"));
        QVERIFY(!splitMapFileName("Slatina", {}, "Slatina"));
        QVERIFY(!splitMapFileName("Slatinany H", {}, "Slatina"));
    }
};

QTEST_GUILESS_MAIN(TestOris)
#include "test_oris.moc"
