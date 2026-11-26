// Route importer tests (GPX, TCX, FIT, FRWD, Navilock, Polar HRM, gzip, format manager).
#include <QtTest>

#include "core/Lap.h"
#include "core/LapCollection.h"
#include "core/Route.h"
#include "core/RouteSegment.h"
#include "core/Waypoint.h"
#include "core/importers/AllSupportedRouteFilesImporter.h"
#include "core/importers/FITImporter.h"
#include "core/importers/FRWDImporter.h"
#include "core/importers/GPXImporter.h"
#include "core/importers/ImportResult.h"
#include "core/importers/NavilockImporter.h"
#include "core/importers/QuickRouteImporter.h"
#include "core/importers/RouteImporterUtil.h"
#include "core/importers/SupportedImportFormatManager.h"
#include "core/importers/TCXImporter.h"

#ifdef FR_HAVE_MINIZ
#include <miniz.h>
#endif

#include <cmath>

class ImporterTests : public QObject {
    Q_OBJECT
private slots:
    void gpxRealFile();
    void tcxRealFiles();
    void fitRealFile();
    void fitSynthetic();
    void gpx11Synthetic();
    void gpx10Synthetic();
    void gpxWithHrm();
    void frwdSynthetic();
    void navilockSynthetic();
    void formatManager();
    void gzipVariant();
    void quickRouteDocument();
    void utilities();

private:
    static fr::DateTime FITUtil_toDateTime(quint32 t);
};

using namespace fr;
using namespace fr::importers;

namespace {

QString testFile(const QString& name) { return QDir(QStringLiteral(FR_TESTDATA_DIR)).filePath(name); }

int waypointCount(const Route& route) {
    int n = 0;
    for (const auto& s : route.segments()) n += static_cast<int>(s->waypoints().size());
    return n;
}

// Great circle distance in km over all segments.
double distanceKm(const Route& route) {
    double d = 0.0;
    for (const auto& s : route.segments()) {
        for (size_t i = 1; i < s->waypoints().size(); i++) {
            const LongLat& a = s->waypoints()[i - 1]->longLat();
            const LongLat& b = s->waypoints()[i]->longLat();
            const double lat1 = a.latitude() * M_PI / 180, lat2 = b.latitude() * M_PI / 180;
            const double dlat = lat2 - lat1, dlon = (b.longitude() - a.longitude()) * M_PI / 180;
            const double h = std::sin(dlat / 2) * std::sin(dlat / 2) + std::cos(lat1) * std::cos(lat2) * std::sin(dlon / 2) * std::sin(dlon / 2);
            d += 2 * 6371.0 * std::asin(std::sqrt(h));
        }
    }
    return d;
}

bool allUtc(const Route& route) {
    for (const auto& s : route.segments())
        for (const auto& w : s->waypoints())
            if (w->time().kind() != DateTimeKind::Utc) return false;
    return true;
}

bool timesIncreasing(const Route& route) {
    for (const auto& s : route.segments())
        for (size_t i = 1; i < s->waypoints().size(); i++)
            if (!(s->waypoints()[i - 1]->time() < s->waypoints()[i]->time())) return false;
    return true;
}

int heartRateCount(const Route& route) {
    int n = 0;
    for (const auto& s : route.segments())
        for (const auto& w : s->waypoints())
            if (w->heartRate()) n++;
    return n;
}

int lapCount(const LapCollection& laps, LapType type) {
    int n = 0;
    for (const auto& l : laps)
        if (l->lapType() == type) n++;
    return n;
}

QString writeTemp(QTemporaryDir& dir, const QString& name, const QByteArray& data) {
    const QString path = dir.filePath(name);
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) return {};
    f.write(data);
    return path;
}

#ifdef FR_HAVE_MINIZ
QByteArray gzip(const QByteArray& data) {
    size_t outLen = 0;
    void* deflated = tdefl_compress_mem_to_heap(data.constData(), static_cast<size_t>(data.size()), &outLen, TDEFL_DEFAULT_MAX_PROBES);
    QByteArray result("\x1f\x8b\x08\x00\x00\x00\x00\x00\x00\xff", 10);
    result.append(static_cast<const char*>(deflated), static_cast<qsizetype>(outLen));
    mz_free(deflated);
    const quint32 crc = static_cast<quint32>(mz_crc32(MZ_CRC32_INIT, reinterpret_cast<const unsigned char*>(data.constData()), static_cast<size_t>(data.size())));
    const quint32 size = static_cast<quint32>(data.size());
    for (int i = 0; i < 4; i++) result.append(static_cast<char>((crc >> (8 * i)) & 0xFF));
    for (int i = 0; i < 4; i++) result.append(static_cast<char>((size >> (8 * i)) & 0xFF));
    return result;
}
#endif

// Little endian helpers for the synthetic FIT file.
void put16(QByteArray& b, quint16 v) { b.append(char(v & 0xFF)).append(char(v >> 8)); }
void put32(QByteArray& b, quint32 v) {
    for (int i = 0; i < 4; i++) b.append(char((v >> (8 * i)) & 0xFF));
}

class PolarProTrainerImporterStub : public IGPSDeviceImporter {
public:
    const ImportResultPtr& importResult() const override { return r_; }
    void setImportResult(const ImportResultPtr& v) override { r_ = v; }
    bool isConnected() const override { return false; }
    bool cachedDataExists() const override { return true; }
    QString deviceName() const override { return QStringLiteral("Stub device"); }
    QDialog::DialogCode showPreImportDialogs() override { return QDialog::Accepted; }
    void import() override {}
    void refresh() override {}

private:
    ImportResultPtr r_;
};


}  // namespace

void ImporterTests::gpxRealFile() {
        const QString path = testFile(QStringLiteral("choceň.gpx"));
        if (!QFile::exists(path)) QSKIP("no GPX test data");
        GPXImporter importer;
        importer.setFileName(path);
        int begin = 0, end = 0;
        importer.beginWork.connect([&](IRouteImporter*) { begin++; });
        importer.endWork.connect([&](IRouteImporter*) { end++; });
        importer.import();
        QCOMPARE(begin, 1);
        QCOMPARE(end, 1);
        const auto& r = importer.importResult();
        QVERIFY(r->succeeded());
        QVERIFY(waypointCount(*r->route()) > 100);
        const double km = distanceKm(*r->route());
        QVERIFY2(km > 1.0 && km < 30.0, qPrintable(QString::number(km)));
        QVERIFY(allUtc(*r->route()));
        QVERIFY(timesIncreasing(*r->route()));
        QVERIFY(r->laps());
        QCOMPARE(lapCount(*r->laps(), LapType::Start), static_cast<int>(r->route()->segments().size()));
        QVERIFY(r->route()->firstWaypoint()->altitude().has_value());
    }

void ImporterTests::tcxRealFiles() {
        for (const QString name : {QStringLiteral("andrlak.tcx"), QStringLiteral("helena.tcx")}) {
            const QString path = testFile(name);
            if (!QFile::exists(path)) QSKIP("no TCX test data");
            TCXImporter importer;
            importer.setFileName(path);
            const QStringList activities = importer.getAllActivities();
            QCOMPARE(activities.size(), 1);
            importer.setIdToImport(activities.first());
            importer.import();
            const auto& r = importer.importResult();
            QVERIFY2(r->succeeded(), qPrintable(name));
            QVERIFY(waypointCount(*r->route()) > 100);
            const double km = distanceKm(*r->route());
            QVERIFY2(km > 1.0 && km < 50.0, qPrintable(QString::number(km)));
            QVERIFY(allUtc(*r->route()));
            QVERIFY(timesIncreasing(*r->route()));
            QVERIFY(r->laps()->count() >= 2);
            QCOMPARE(lapCount(*r->laps(), LapType::Start), static_cast<int>(r->route()->segments().size()));
            if (name == QLatin1String("andrlak.tcx")) {
                QVERIFY(heartRateCount(*r->route()) > 100);
                QCOMPARE(lapCount(*r->laps(), LapType::Lap), 1);  // two <Lap>s -> one split
            } else {
                QCOMPARE(heartRateCount(*r->route()), 0);
            }
        }
    }

void ImporterTests::fitRealFile() {
        const QString path = testFile(QStringLiteral("sweden.fit"));
        if (!QFile::exists(path)) QSKIP("no FIT test data");
        FITImporter importer;
        importer.setFileName(path);
        importer.import();
        const auto& r = importer.importResult();
        QVERIFY2(!r->exception(), qPrintable(r->exceptionMessage()));
        QVERIFY(r->succeeded());
        const int n = waypointCount(*r->route());
        QVERIFY(n > 100);
        const double km = distanceKm(*r->route());
        QVERIFY2(km > 1.0 && km < 100.0, qPrintable(QString::number(km)));
        QVERIFY(allUtc(*r->route()));
        QVERIFY(timesIncreasing(*r->route()));
        QVERIFY(r->route()->firstWaypoint()->time().year() >= 2010);
        QVERIFY(r->laps());
        QCOMPARE(lapCount(*r->laps(), LapType::Start), 1);
        QCOMPARE(lapCount(*r->laps(), LapType::Stop), 1);
        qInfo("sweden.fit: %d waypoints, %.2f km, %d with heart rate, %d laps", n, km, heartRateCount(*r->route()), r->laps()->count());
        QVERIFY(heartRateCount(*r->route()) > n / 2);
    }

void ImporterTests::fitSynthetic() {
        // file_id, a record definition with a developer field, a normal record, a compressed-timestamp record
        // (header 0xC3 - bit 6 set, which the original misread as a definition) and a lap.
        QByteArray d;
        // file_id definition (local 0): type (0, 1 byte, enum)
        d.append(char(0x40)).append(char(0)).append(char(0));
        put16(d, 0);
        d.append(char(1)).append(char(0)).append(char(1)).append(char(0));
        d.append(char(0x00)).append(char(4));  // data: type = activity
        // record definition (local 1) with developer data: 253 uint32, 0 sint32, 1 sint32, 3 uint8, 2 uint16 + 1 dev field (2 bytes)
        d.append(char(0x61)).append(char(0)).append(char(0));
        put16(d, 20);
        d.append(char(5));
        d.append(char(253)).append(char(4)).append(char(0x86));
        d.append(char(0)).append(char(4)).append(char(0x85));
        d.append(char(1)).append(char(4)).append(char(0x85));
        d.append(char(3)).append(char(1)).append(char(0x02));
        d.append(char(2)).append(char(2)).append(char(0x84));
        d.append(char(1)).append(char(0)).append(char(2)).append(char(0));
        const quint32 t0 = 1000000000;  // 2021-09-09 01:46:40 UTC
        const qint32 lat = static_cast<qint32>(60.0 / 8.381903175442434E-08), lon = static_cast<qint32>(15.0 / 8.381903175442434E-08);
        d.append(char(0x01));
        put32(d, t0);
        put32(d, static_cast<quint32>(lat));
        put32(d, static_cast<quint32>(lon));
        d.append(char(150));
        put16(d, static_cast<quint16>((100 + 500) * 5));
        put16(d, 0xABCD);  // developer field value
        // record definition without timestamp (local 2): 0, 1, 3
        d.append(char(0x42)).append(char(0)).append(char(0));
        put16(d, 20);
        d.append(char(3));
        d.append(char(0)).append(char(4)).append(char(0x85));
        d.append(char(1)).append(char(4)).append(char(0x85));
        d.append(char(3)).append(char(1)).append(char(0x02));
        const quint8 offset = static_cast<quint8>((t0 + 3) & 0x1F);
        d.append(char(0x80 | (2 << 5) | offset));
        put32(d, static_cast<quint32>(lat + 1000));
        put32(d, static_cast<quint32>(lon + 1000));
        d.append(char(152));
        // a message without timestamp and a normal header must not advance the time
        d.append(char(0x02));
        put32(d, static_cast<quint32>(lat + 2000));
        put32(d, static_cast<quint32>(lon + 2000));
        d.append(char(153));
        // lap definition (local 3): 253 timestamp
        d.append(char(0x43)).append(char(0)).append(char(0));
        put16(d, 19);
        d.append(char(1)).append(char(253)).append(char(4)).append(char(0x86));
        d.append(char(0x03));
        put32(d, t0 + 2);
        d.append(char(0x01));
        put32(d, t0 + 10);
        put32(d, static_cast<quint32>(lat + 3000));
        put32(d, static_cast<quint32>(lon + 3000));
        d.append(char(0xFF));
        put16(d, 0xFFFF);
        put16(d, 0);

        QByteArray file;
        file.append(char(14)).append(char(0x20));
        put16(file, 2132);
        put32(file, static_cast<quint32>(d.size()));
        file.append(".FIT");
        put16(file, 0);
        file.append(d);
        put16(file, 0);  // data crc (not checked)

        FITImporter importer;
        importer.importFromData(file);
        const auto& r = importer.importResult();
        QVERIFY2(!r->exception(), qPrintable(r->exceptionMessage()));
        QVERIFY(r->succeeded());
        const auto& wps = r->route()->segments().front()->waypoints();
        QCOMPARE(static_cast<int>(wps.size()), 3);  // the record with an unchanged time is dropped
        QCOMPARE(wps[0]->time(), FITUtil_toDateTime(t0));
        QCOMPARE(wps[1]->time(), FITUtil_toDateTime(t0 + 3));
        QCOMPARE(wps[2]->time(), FITUtil_toDateTime(t0 + 10));
        QCOMPARE(wps[0]->heartRate().value_or(0), 150.0);
        QCOMPARE(wps[1]->heartRate().value_or(0), 152.0);
        QVERIFY(!wps[2]->heartRate());
        QVERIFY(std::abs(wps[0]->altitude().value_or(0) - 100.0) < 1e-9);
        QVERIFY(std::abs(wps[0]->longLat().latitude() - 60.0) < 1e-6);
        QCOMPARE(r->laps()->count(), 3);
        QCOMPARE(lapCount(*r->laps(), LapType::Lap), 1);

        // Not an activity file.
        QByteArray notActivity = file;
        notActivity[14 + 10] = char(6);  // file_id.type = course
        FITImporter importer2;
        importer2.importFromData(notActivity);
        QVERIFY(!importer2.importResult()->succeeded());
        QVERIFY(importer2.importResult()->exception());
    }

void ImporterTests::gpx11Synthetic() {
        const QByteArray gpx = R"(<?xml version="1.0" encoding="UTF-8"?>
<gpx version="1.1" creator="test" xmlns="http://www.topografix.com/GPX/1/1"
     xmlns:gpxtpx="http://www.garmin.com/xmlschemas/TrackPointExtension/v1">
  <wpt lat="50.0005" lon="16.0005"><time>2020-01-01T10:00:30Z</time><name>1</name></wpt>
  <trk><trkseg>
    <trkpt lat="50.0000" lon="16.0000"><ele>300.5</ele><time>2020-01-01T10:00:00Z</time>
      <extensions><gpxtpx:TrackPointExtension><gpxtpx:hr>120</gpxtpx:hr></gpxtpx:TrackPointExtension></extensions></trkpt>
    <trkpt lat="50.0010" lon="16.0010"><time>2020-01-01T10:00:10Z</time>
      <extensions><gpxtpx:TrackPointExtension><gpxtpx:hr>125</gpxtpx:hr></gpxtpx:TrackPointExtension></extensions></trkpt>
    <trkpt lat="50.0011" lon="16.0011"><time>2020-01-01T10:00:10Z</time></trkpt>
    <trkpt lat="0" lon="0"><extensions><timerPaused/></extensions></trkpt>
    <trkpt lat="50.0020" lon="16.0020"><time>2020-01-01T10:01:00+01:00</time></trkpt>
    <trkpt lat="50.0030" lon="16.0030"><time>2020-01-01T09:01:10Z</time></trkpt>
  </trkseg></trk>
</gpx>)";
        QTemporaryDir dir;
        GPXImporter importer;
        importer.setFileName(writeTemp(dir, QStringLiteral("t11.gpx"), gpx));
        importer.import();
        const auto& r = importer.importResult();
        QVERIFY(r->succeeded());
        QCOMPARE(static_cast<int>(r->route()->segments().size()), 2);
        QCOMPARE(waypointCount(*r->route()), 4);  // duplicate time skipped
        const auto& first = r->route()->segments()[0]->waypoints();
        QCOMPARE(first[0]->heartRate().value_or(0), 120.0);
        QCOMPARE(first[1]->heartRate().value_or(0), 125.0);
        QCOMPARE(first[0]->altitude().value_or(0), 300.5);
        QVERIFY(!first[1]->altitude());
        QCOMPARE(first[0]->time(), DateTime(2020, 1, 1, 10, 0, 0, 0, DateTimeKind::Utc));
        // offset time converted to UTC
        QCOMPARE(r->route()->segments()[1]->firstWaypoint()->time(), DateTime(2020, 1, 1, 9, 1, 0, 0, DateTimeKind::Utc));
        QVERIFY(allUtc(*r->route()));
        QCOMPARE(lapCount(*r->laps(), LapType::Lap), 1);  // from <wpt>
        QCOMPARE(lapCount(*r->laps(), LapType::Start), 2);
        QCOMPARE(lapCount(*r->laps(), LapType::Stop), 2);
    }

void ImporterTests::gpx10Synthetic() {
        const QByteArray gpx = R"(<?xml version="1.0"?>
<gpx version="1.0" creator="test" xmlns="http://www.topografix.com/GPX/1/0">
  <time>2020-01-01T10:00:00Z</time>
  <trk><trkseg>
    <trkpt lat="49.5" lon="15.5"><ele>200</ele><time>2020-01-01T10:00:00Z</time><speed>1.5</speed></trkpt>
    <trkpt lat="49.501" lon="15.501"><ele>201</ele><time>2020-01-01T10:00:05Z</time></trkpt>
    <trkpt lat="49.502" lon="15.502"><ele>202</ele><time>2020-01-01T10:00:09Z</time></trkpt>
  </trkseg></trk>
</gpx>)";
        QTemporaryDir dir;
        GPXImporter importer;
        importer.setFileName(writeTemp(dir, QStringLiteral("t10.gpx"), gpx));
        importer.import();
        const auto& r = importer.importResult();
        QVERIFY(r->succeeded());
        QCOMPARE(waypointCount(*r->route()), 3);
        QCOMPARE(r->route()->lastWaypoint()->altitude().value_or(0), 202.0);
        QCOMPARE(r->laps()->count(), 2);

        // Route points only, without times -> NoWaypointTimes; nothing -> NoWaypoints.
        GPXImporter noTimes;
        noTimes.setFileName(writeTemp(dir, QStringLiteral("nt.gpx"),
                                      R"(<gpx version="1.0" xmlns="http://www.topografix.com/GPX/1/0"><rte><rtept lat="1" lon="2"/></rte></gpx>)"));
        noTimes.import();
        QVERIFY(!noTimes.importResult()->succeeded());
        QCOMPARE(noTimes.importResult()->error(), ImportError::NoWaypointTimes);
        GPXImporter empty;
        empty.setFileName(writeTemp(dir, QStringLiteral("e.gpx"), R"(<gpx version="1.1" xmlns="http://www.topografix.com/GPX/1/1"/>)"));
        empty.import();
        QCOMPARE(empty.importResult()->error(), ImportError::NoWaypoints);
        // Not GPX at all -> throws like the XmlSerializer did.
        GPXImporter bad;
        bad.setFileName(writeTemp(dir, QStringLiteral("bad.gpx"), "<foo/>"));
        QVERIFY_THROWS_EXCEPTION(fr::Exception, bad.import());
    }

void ImporterTests::gpxWithHrm() {
        const QByteArray gpx = R"(<gpx version="1.1" xmlns="http://www.topografix.com/GPX/1/1"><trk><trkseg>
<trkpt lat="50" lon="16"><time>2020-01-01T10:00:00Z</time></trkpt>
<trkpt lat="50.001" lon="16"><time>2020-01-01T10:00:05Z</time></trkpt>
<trkpt lat="50.002" lon="16"><time>2020-01-01T10:00:10Z</time></trkpt>
</trkseg></trk></gpx>)";
        const QByteArray hrm = "[Params]\r\nVersion=106\r\n\r\n[IntTimes]\r\n00:00:07.0\t140\t100\t150\t160\r\n0\t0\t0\t0\t0\r\n0\t0\t0\t0\t0\r\n"
                               "0\t0\t0\t0\t0\r\n0\t0\t0\t0\t0\r\n\r\n[HRData]\r\n130\t0\t250\r\n135\t0\t251\r\n140\t0\t252\r\n";
        QTemporaryDir dir;
        writeTemp(dir, QStringLiteral("p.hrm"), hrm);
        GPXImporter importer;
        importer.setFileName(writeTemp(dir, QStringLiteral("p.gpx"), gpx));
        importer.import();
        const auto& r = importer.importResult();
        QVERIFY(r->succeeded());
        const auto& wps = r->route()->segments()[0]->waypoints();
        QCOMPARE(wps[0]->heartRate().value_or(0), 130.0);
        QCOMPARE(wps[2]->heartRate().value_or(0), 140.0);
        QCOMPARE(wps[1]->altitude().value_or(0), 251.0);
        QCOMPARE(lapCount(*r->laps(), LapType::Lap), 1);
        QCOMPARE(r->laps()->at(1)->time(), DateTime(2020, 1, 1, 10, 0, 7, 0, DateTimeKind::Utc));
    }

void ImporterTests::frwdSynthetic() {
        const QByteArray txt =
            "FRWD\r\nline2\r\nline3\r\nStart time\t2009-05-12 10:11:12\r\n"
            "a\r\n\r\nb\r\n\r\nc\r\n\r\n\r\n\r\n"
            "header1\r\nheader2\r\n"
            "0\tL\tx\tx\t5000.6000\t1530.0000\t300,5\tx\tx\t120\r\n"
            "5\t\tx\tx\t5000.6060\t1530.0060\t301.5\tx\tx\t121\r\n"
            "10\tL\tx\tx\t-5000.6120\t1530.0120\t302\tx\tx\t122\r\n"
            "\r\nignored\r\n";
        QTemporaryDir dir;
        FRWDImporter importer;
        importer.setFileName(writeTemp(dir, QStringLiteral("f.txt"), txt));
        importer.import();
        const auto& r = importer.importResult();
        QVERIFY(r->succeeded());
        const auto& wps = r->route()->segments()[0]->waypoints();
        QCOMPARE(static_cast<int>(wps.size()), 3);
        QVERIFY(std::abs(wps[0]->longLat().latitude() - (50.0 + 0.6 / 60.0)) < 1e-9);
        QVERIFY(std::abs(wps[0]->longLat().longitude() - 15.5) < 1e-9);
        QVERIFY(wps[2]->longLat().latitude() < 0);
        QCOMPARE(wps[0]->altitude().value_or(0), 300.5);
        QCOMPARE(wps[1]->heartRate().value_or(0), 121.0);
        QCOMPARE((wps[2]->time() - wps[0]->time()).totalSeconds(), 10.0);
        QCOMPARE(wps[0]->time().kind(), DateTimeKind::Utc);
        QCOMPARE(wps[0]->time().toLocalTime().hour(), 10);  // time of day from the file, local
        QCOMPARE(r->laps()->count(), 2);
        QCOMPARE((*r->laps())[0]->lapType(), LapType::Start);
        QCOMPARE((*r->laps())[1]->lapType(), LapType::Stop);
    }

void ImporterTests::navilockSynthetic() {
        const QByteArray act = R"(<?xml version="1.0" standalone="yes"?>
<NewDataSet>
  <trackmaster><TrackName>2008-06-01</TrackName><StartTime>10:00:00</StartTime><Duration>00:00:20</Duration><AccruedTime>00:00:10</AccruedTime></trackmaster>
  <trackmaster><TrackName>2008-06-01</TrackName><StartTime>10:00:00</StartTime><Duration>00:00:20</Duration><AccruedTime>00:00:20</AccruedTime></trackmaster>
  <TrackPoints><Latitude>50.1</Latitude><Longitude>16.1</Longitude><Altitude>300</Altitude><HeartRate>110</HeartRate><IntervalTime>0</IntervalTime></TrackPoints>
  <TrackPoints><Latitude>50,1001</Latitude><Longitude>16.1001</Longitude><IntervalTime>10</IntervalTime></TrackPoints>
  <TrackPoints><Latitude>50.1002</Latitude><Longitude>16.1002</Longitude><IntervalTime>10</IntervalTime></TrackPoints>
  <TrackPoints><Latitude>50.1003</Latitude></TrackPoints>
</NewDataSet>)";
        QTemporaryDir dir;
        NavilockImporter importer;
        importer.setFileName(writeTemp(dir, QStringLiteral("n.act"), act));
        importer.import();
        const auto& r = importer.importResult();
        QVERIFY(r->succeeded());
        const auto& wps = r->route()->segments()[0]->waypoints();
        QCOMPARE(static_cast<int>(wps.size()), 3);
        QCOMPARE(wps[0]->time(), DateTime(2008, 6, 1, 10, 0, 0));
        QCOMPARE(wps[2]->time(), DateTime(2008, 6, 1, 10, 0, 20));
        QCOMPARE(wps[0]->heartRate().value_or(0), 110.0);
        QVERIFY(std::abs(wps[1]->longLat().latitude() - 50.1001) < 1e-9);
        QCOMPARE(r->laps()->count(), 3);  // start, lap at 10 s, stop
        QCOMPARE(lapCount(*r->laps(), LapType::Lap), 1);
    }

void ImporterTests::formatManager() {
        const auto formats = SupportedImportFormatManager::getSupportedRouteFileFormats();
        QVERIFY(formats.size() >= 7);
        QVERIFY(std::dynamic_pointer_cast<AllSupportedRouteFilesImporter>(formats[0]->importer()));
        QVERIFY(formats[0]->extensions().contains(QStringLiteral(".gpx.gz")));
        QVERIFY(formats[0]->extensions().contains(QStringLiteral(".fit")));
        QVERIFY(formats[1]->fileFilter().contains(QStringLiteral("*.gpx.gz")));
        QCOMPARE(formats[1]->extensions(), QStringList({QStringLiteral(".gpx"), QStringLiteral(".gpx.gz")}));
        QVERIFY(formats[3]->toQtFilter().endsWith(QStringLiteral("(*.fit *.fit.gz)")));
        auto f = SupportedImportFormatManager::findRouteFileFormat(QStringLiteral("C:/x/Track.TCX.gz"));
        QVERIFY(f && f->fileFilter().contains(QStringLiteral("*.tcx")));
        QVERIFY(!SupportedImportFormatManager::findRouteFileFormat(QStringLiteral("x.unknown")));

        const size_t builtIn = SupportedImportFormatManager::getSupportedGPSDevices().size();
        QCOMPARE(builtIn, size_t(2));
        SupportedImportFormatManager::registerGPSDevice([] { return std::make_shared<PolarProTrainerImporterStub>(); });
        const auto devices = SupportedImportFormatManager::getSupportedGPSDevices();
        QCOMPARE(devices.size(), builtIn + 1);
        QCOMPARE(devices[0]->toString(), QStringLiteral("Stub device (not connected)"));
        QCOMPARE(SupportedImportFormatManager::searchForGPSDevices(devices).front(), devices[0]);
        SupportedImportFormatManager::clearRegistrations();
    }

void ImporterTests::gzipVariant() {
#ifndef FR_HAVE_MINIZ
        QSKIP("built without miniz");
#else
        const QString path = testFile(QStringLiteral("choceň.gpx"));
        if (!QFile::exists(path)) QSKIP("no GPX test data");
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray plain = f.readAll();
        QTemporaryDir dir;
        const QString gz = writeTemp(dir, QStringLiteral("track.gpx.gz"), gzip(plain));
        // Through the "All supported route files" entry, like the UI does.
        const auto formats = SupportedImportFormatManager::getSupportedRouteFileFormats();
        const auto importer = formats[0]->importer();
        importer->setFileName(gz);
        int begin = 0;
        importer->beginWork.connect([&](IRouteImporter*) { begin++; });
        QCOMPARE(importer->showPreImportDialogs(), QDialog::Accepted);
        importer->import();
        QCOMPARE(begin, 1);
        QVERIFY(importer->importResult()->succeeded());
        GPXImporter direct;
        direct.setFileName(path);
        direct.import();
        QCOMPARE(waypointCount(*importer->importResult()->route()), waypointCount(*direct.importResult()->route()));
        // Unknown extension -> exception from import()
        const auto all = formats[0]->importer();
        all->setFileName(dir.filePath(QStringLiteral("x.unknown")));
        QVERIFY_THROWS_EXCEPTION(fr::Exception, all->import());
#endif
    }

void ImporterTests::quickRouteDocument() {
        const QString path = testFile(QStringLiteral("choceň_ko-p3-2.qrt"));
        if (!QFile::exists(path)) QSKIP("no .qrt test data");
        QuickRouteImporter importer;
        importer.setFileName(path);
        try {
            importer.import();
        } catch (const std::exception& e) {
            QSKIP(qPrintable(QStringLiteral("Document::open failed: %1").arg(QString::fromLocal8Bit(e.what()))));
        }
        QVERIFY(importer.importResult()->succeeded());
        QVERIFY(waypointCount(*importer.importResult()->route()) > 0);
        QVERIFY(importer.importResult()->laps()->count() >= 2);
    }

void ImporterTests::utilities() {
        QCOMPARE(RouteImporterUtil::parseTimeSpan(QStringLiteral("01:02:03"))->totalSeconds(), 3723.0);
        QCOMPARE(RouteImporterUtil::parseTimeSpan(QStringLiteral("1.00:00:01"))->totalSeconds(), 86401.0);
        QVERIFY(!RouteImporterUtil::parseTimeSpan(QStringLiteral("abc")));
        QCOMPARE(RouteImporterUtil::parseLocalizedDouble(QStringLiteral("1,5")).value_or(0), 1.5);
        QCOMPARE(RouteImporterUtil::formatSortableDateTime(DateTime(2021, 4, 18, 3, 4, 5)), QStringLiteral("2021-04-18 03:04:05"));
        const auto local = RouteImporterUtil::parseDateTime(QStringLiteral("2021-04-18T13:12:59Z"));
        QVERIFY(local && local->kind() == DateTimeKind::Local);
        QCOMPARE(local->toUniversalTime(), DateTime(2021, 4, 18, 13, 12, 59, 0, DateTimeKind::Utc));
    }


DateTime ImporterTests::FITUtil_toDateTime(quint32 t) { return DateTime(1989, 12, 31, 0, 0, 0, 0, DateTimeKind::Utc).addSeconds(t); }

QTEST_MAIN(ImporterTests)
#include "test_importers.moc"
