// Foundation tests.
#include <QtTest>

#include "core/Foundation.h"
#include "core/GeneralMatrix.h"

using namespace fr;

class FoundationTests : public QObject {
    Q_OBJECT
private slots:
    void dateTimeTicks() {
        DateTime d(2020, 4, 4, 14, 41, 3, 0, DateTimeKind::Utc);
        QCOMPARE(d.ticks(), 637216080630000000LL);  // .NET: new DateTime(2020,4,4,14,41,3).Ticks
        QCOMPARE(d.year(), 2020);
        QCOMPARE(d.month(), 4);
        QCOMPARE(d.day(), 4);
        QCOMPARE(d.hour(), 14);
        QCOMPARE(DateTime::fromBinaryRaw(d.toBinaryRaw()).kind(), DateTimeKind::Utc);
        auto p = DateTime::parseIso("2020-04-04T14:41:03Z");
        QVERIFY(p.has_value());
        QCOMPARE(p->ticks(), d.ticks());
        auto q = DateTime::parseIso("2020-04-04T16:41:03.5+02:00");
        QCOMPARE(q->ticks(), d.ticks() + 5000000);
    }
    void matrixInverse() {
        GeneralMatrix m(3, 3);
        double v[3][3] = {{2, 1, 0}, {1, 3, 1}, {0, 1, 4}};
        for (int i = 0; i < 3; i++)
            for (int j = 0; j < 3; j++) m.setElement(i, j, v[i][j]);
        GeneralMatrix id = m * m.inverse();
        for (int i = 0; i < 3; i++)
            for (int j = 0; j < 3; j++) QVERIFY(std::abs(id.getElement(i, j) - (i == j ? 1.0 : 0.0)) < 1e-12);
        QCOMPARE(m.rank(), 3);
    }
    void projection() {
        LongLat origin(15.75, 49.98);
        LongLat p(15.76, 49.99);
        LongLat back = LongLat::deproject(p.project(origin), origin);
        QVERIFY(std::abs(back.longitude() - p.longitude()) < 1e-9);
        QVERIFY(std::abs(back.latitude() - p.latitude()) < 1e-9);
    }
    void formatting() {
        QCOMPARE(fr::format(QString("Ascent: {0} m of {1}"), QStringList{"12", "40"}), QString("Ascent: 12 m of 40"));
        QLocale c(QLocale::C);
        QCOMPARE(formatNumber(3.14159, "0.0", c), QString("3.1"));
        QCOMPARE(formatNumber(3.0, "0.0#", c), QString("3.0"));
        QCOMPARE(formatNumber(3.456, "0.0#", c), QString("3.46"));
        QCOMPARE(formatNumber(7, "00", c), QString("07"));
        QCOMPARE(formatNumber(2.5, "0", c), QString("3"));
    }
};

QTEST_MAIN(FoundationTests)
#include "test_foundation.moc"
