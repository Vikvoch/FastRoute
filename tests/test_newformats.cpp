// Tests for the additional activity importers (KML/KMZ, IGC, NMEA, Suunto SML, PWX) and gzip support.
#include <QtTest>

#include "core/Lap.h"
#include "core/LapCollection.h"
#include "core/Route.h"
#include "core/importers/CompressedFile.h"
#include "core/importers/IgcImporter.h"
#include "core/importers/KmlImporter.h"
#include "core/importers/NmeaImporter.h"
#include "core/importers/PwxImporter.h"
#include "core/importers/SuuntoSmlImporter.h"
#include "newformats_samples.h"

#ifdef FR_HAVE_MINIZ
#include <miniz.h>
#endif

#include <cmath>

using namespace fr;
using namespace fr::importers;

namespace {

QString nmeaSentence(const QString& body) {
    int checksum = 0;
    for (QChar c : body) checksum ^= c.toLatin1();
    return QStringLiteral("$%1*%2").arg(body, QStringLiteral("%1").arg(checksum, 2, 16, QLatin1Char('0')).toUpper());
}

DateTime utc(int y, int mo, int d, int h, int mi, int s, int ms = 0) { return DateTime(y, mo, d, h, mi, s, ms, DateTimeKind::Utc); }

std::vector<WaypointPtr> allWaypoints(const Route& route) {
    std::vector<WaypointPtr> r;
    for (const auto& s : route.segments())
        for (const auto& w : s->waypoints()) r.push_back(w);
    return r;
}

int countLaps(const LapCollection& laps, LapType type) {
    int n = 0;
    for (const auto& l : laps)
        if (l->lapType() == type) n++;
    return n;
}

#ifdef FR_HAVE_MINIZ
QByteArray gzip(const QByteArray& data) {
    size_t compressedSize = 0;
    void* compressed = tdefl_compress_mem_to_heap(data.constData(), static_cast<size_t>(data.size()), &compressedSize, TDEFL_DEFAULT_MAX_PROBES);
    QByteArray result = QByteArray::fromHex("1f8b08000000000000ff");
    result.append(static_cast<const char*>(compressed), static_cast<qsizetype>(compressedSize));
    mz_free(compressed);
    const auto crc = static_cast<uint32_t>(mz_crc32(MZ_CRC32_INIT, reinterpret_cast<const unsigned char*>(data.constData()), static_cast<size_t>(data.size())));
    const auto size = static_cast<uint32_t>(data.size());
    for (int i = 0; i < 4; i++) result.append(static_cast<char>((crc >> (8 * i)) & 0xFF));
    for (int i = 0; i < 4; i++) result.append(static_cast<char>((size >> (8 * i)) & 0xFF));
    return result;
}

QByteArray zip(const char* entryName, const QByteArray& content) {
    mz_zip_archive archive{};
    if (!mz_zip_writer_init_heap(&archive, 0, 0)) return {};
    mz_zip_writer_add_mem(&archive, "files/readme.txt", "x", 1, MZ_DEFAULT_COMPRESSION);
    mz_zip_writer_add_mem(&archive, entryName, content.constData(), static_cast<size_t>(content.size()), MZ_DEFAULT_COMPRESSION);
    void* buffer = nullptr;
    size_t size = 0;
    mz_zip_writer_finalize_heap_archive(&archive, &buffer, &size);
    QByteArray result(static_cast<const char*>(buffer), static_cast<qsizetype>(size));
    mz_zip_writer_end(&archive);
    return result;
}
#endif


}  // namespace

class NewFormatsTests : public QObject {
    Q_OBJECT

    QTemporaryDir dir_;

    QString write(const QString& name, const QByteArray& data) {
        const QString path = dir_.filePath(name);
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly)) return {};
        f.write(data);
        return path;
    }

    static ImportResultPtr run(ActivityFileImporter& importer, const QString& path) {
        importer.setFileName(path);
        importer.import();
        return importer.importResult();
    }

private slots:
    void initTestCase() { QVERIFY(dir_.isValid()); }

    void kmlGxTrack() {
        KmlImporter importer;
        const auto r = run(importer, write(QStringLiteral("track.kml"), samples::kGxTrackKml));
        QVERIFY(r->succeeded());
        QCOMPARE(r->route()->segments().size(), size_t(2));
        const auto w = allWaypoints(*r->route());
        QCOMPARE(w.size(), size_t(5));
        QCOMPARE(w[0]->time(), utc(2020, 5, 1, 10, 0, 0));
        QCOMPARE(w[0]->time().kind(), DateTimeKind::Utc);
        QCOMPARE(w[2]->time(), utc(2020, 5, 1, 10, 0, 10));
        QCOMPARE(w[1]->longLat().longitude(), 18.0001);
        QCOMPARE(w[1]->longLat().latitude(), 59.0001);
        QCOMPARE(*w[1]->altitude(), 11.5);
        QCOMPARE(*w[1]->heartRate(), 125.0);
        QVERIFY(!w[3]->heartRate().has_value());
        QCOMPARE(r->laps()->count(), 4);
        QCOMPARE(countLaps(*r->laps(), LapType::Start), 2);
        QCOMPARE(countLaps(*r->laps(), LapType::Stop), 2);
    }

    void kmz() {
#ifndef FR_HAVE_MINIZ
        QSKIP("built without miniz");
#else
        KmlImporter importer;
        const auto r = run(importer, write(QStringLiteral("track.kmz"), zip("doc.kml", samples::kGxTrackKml)));
        QVERIFY(r->succeeded());
        QCOMPARE(allWaypoints(*r->route()).size(), size_t(5));
#endif
    }

    void kmlNoTimes() {
        const QByteArray kml = samples::kNoTimesKml;
        KmlImporter importer;
        const auto r = run(importer, write(QStringLiteral("notimes.kml"), kml));
        QVERIFY(!r->succeeded());
        QCOMPARE(r->error(), ImportError::NoWaypointTimes);
        QVERIFY(!r->errorMessage().isEmpty());

        const auto empty = KmlImporter::parse(QByteArray(samples::kEmptyKml));
        QCOMPARE(empty.waypointCount, 0);
        QVERIFY(!empty.errorMessage.isEmpty());
    }

    void kmlPointPlacemarksAndTimeSpan() {
        const QByteArray points = samples::kPointsKml;
        auto a = KmlImporter::parse(points);
        QCOMPARE(a.segments.size(), size_t(1));
        QCOMPARE(a.segments[0]->waypoints().size(), size_t(2));
        QCOMPARE(a.segments[0]->waypoints()[0]->time(), utc(2020, 5, 1, 10, 0, 0));
        QCOMPARE(a.segments[0]->waypoints()[0]->longLat().longitude(), 18.0);

        const QByteArray span = samples::kTimeSpanKml;
        auto b = KmlImporter::parse(span);
        QCOMPARE(b.timedWaypointCount, 3);
        const auto& w = b.segments[0]->waypoints();
        QCOMPARE(w.front()->time(), utc(2020, 5, 1, 10, 0, 0));
        QCOMPARE(w[1]->time(), utc(2020, 5, 1, 10, 0, 10));
        QCOMPARE(w.back()->time(), utc(2020, 5, 1, 10, 0, 30));
    }

    void igc() {
        const QByteArray igc1 =
            "AXXXABC FLIGHT:1\r\n"
            "HFDTE010203\r\n"
            "HFPLTPILOTINCHARGE: Test\r\n"
            "B2359585906123N01801234EA0010000120\r\n"
            "B2359595906124N01801235EA0010100121\r\n"
            "B2359595906124N01801235EA0010100121\r\n"  // duplicate time -> skipped
            "B0000015906125S01801236WV0010200000\r\n"  // rollover, southern/western, 2D fix -> pressure altitude
            "LXXX comment\r\n"
            "GABCDEF\r\n";
        IgcImporter importer;
        const auto r = run(importer, write(QStringLiteral("flight.igc"), igc1));
        QVERIFY(r->succeeded());
        const auto w = allWaypoints(*r->route());
        QCOMPARE(w.size(), size_t(3));
        QCOMPARE(w[0]->time(), utc(2003, 2, 1, 23, 59, 58));
        QCOMPARE(w[2]->time(), utc(2003, 2, 2, 0, 0, 1));
        QVERIFY(std::abs(w[0]->longLat().latitude() - (59 + 6.123 / 60.0)) < 1e-9);
        QVERIFY(std::abs(w[0]->longLat().longitude() - (18 + 1.234 / 60.0)) < 1e-9);
        QVERIFY(std::abs(w[2]->longLat().latitude() + (59 + 6.125 / 60.0)) < 1e-9);
        QVERIFY(std::abs(w[2]->longLat().longitude() + (18 + 1.236 / 60.0)) < 1e-9);
        QCOMPARE(*w[0]->altitude(), 120.0);
        QCOMPARE(*w[2]->altitude(), 102.0);
        QCOMPARE(r->laps()->count(), 2);

        const QByteArray igc2 = "HFDTEDATE:150722,01\nB1200005906123N01801234EA0010000120\nB1200105906223N01801334EA0010000125\n";
        const auto a = IgcImporter::parse(igc2);
        QCOMPARE(a.timedWaypointCount, 2);
        QCOMPARE(a.segments[0]->waypoints()[1]->time(), utc(2022, 7, 15, 12, 0, 10));

        const auto noDate = IgcImporter::parse("B1200005906123N01801234EA0010000120\n");
        QCOMPARE(noDate.waypointCount, 1);
        QCOMPARE(noDate.timedWaypointCount, 0);
        QVERIFY(!noDate.errorMessage.isEmpty());
    }

    void nmea() {
        QCOMPARE(NmeaImporter::isChecksumValid(QStringLiteral("$GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,*47")), true);
        QStringList lines;
        lines << nmeaSentence(QStringLiteral("GPGGA,235958.00,5906.1220,N,01801.2330,E,1,08,0.9,44.0,M,20.0,M,,"));  // before first RMC
        lines << nmeaSentence(QStringLiteral("GPRMC,235959.00,A,5906.1230,N,01801.2340,E,0.5,0.0,010203,,,A"));
        lines << nmeaSentence(QStringLiteral("GPGGA,235959.00,5906.1230,N,01801.2340,E,1,08,0.9,45.3,M,20.0,M,,"));
        lines << QStringLiteral("2003-02-02 00:00:00 ") + nmeaSentence(QStringLiteral("GNGGA,000000.00,5906.1240,N,01801.2350,E,2,08,0.9,46.0,M,20.0,M,,"));
        lines << nmeaSentence(QStringLiteral("GNRMC,000000.00,A,5906.1240,N,01801.2350,E,0.5,0.0,020203,,,A"));
        QString bad = nmeaSentence(QStringLiteral("GPRMC,000001.00,A,5906.1250,N,01801.2360,E,0.5,0.0,020203,,,A"));
        bad[bad.size() - 1] = bad.endsWith(QLatin1Char('0')) ? QLatin1Char('1') : QLatin1Char('0');
        lines << bad;                                                                                       // bad checksum
        lines << nmeaSentence(QStringLiteral("GPGGA,000002.00,5906.1260,N,01801.2370,E,0,00,99.9,,M,,M,,"));        // no fix
        lines << nmeaSentence(QStringLiteral("GPRMC,000003.00,V,5906.1270,N,01801.2380,E,0.5,0.0,020203,,,N"));     // invalid
        lines << nmeaSentence(QStringLiteral("GPGSV,3,1,11,03,03,111,00,04,15,270,00,06,01,010,00,13,06,292,00"));
        lines << nmeaSentence(QStringLiteral("GPGGA,000004.00,5906.1280,N,01801.2390,E,1,08,0.9,47.0,M,20.0,M,,"));  // GGA only, after RMC

        NmeaImporter importer;
        const auto r = run(importer, write(QStringLiteral("log.nmea"), lines.join(QStringLiteral("\r\n")).toLatin1()));
        QVERIFY(r->succeeded());
        const auto w = allWaypoints(*r->route());
        QCOMPARE(w.size(), size_t(4));
        QCOMPARE(w[0]->time(), utc(2003, 2, 1, 23, 59, 58));
        QCOMPARE(w[1]->time(), utc(2003, 2, 1, 23, 59, 59));
        QCOMPARE(w[2]->time(), utc(2003, 2, 2, 0, 0, 0));
        QCOMPARE(w[3]->time(), utc(2003, 2, 2, 0, 0, 4));
        QCOMPARE(*w[1]->altitude(), 45.3);
        QCOMPARE(*w[2]->altitude(), 46.0);
        QVERIFY(std::abs(w[1]->longLat().latitude() - (59 + 6.123 / 60.0)) < 1e-9);
        QVERIFY(std::abs(w[1]->longLat().longitude() - (18 + 1.234 / 60.0)) < 1e-9);

        const auto ggaOnly = NmeaImporter::parse(nmeaSentence(QStringLiteral("GPGGA,000004.00,5906.1280,N,01801.2390,E,1,08,0.9,47.0,M,20.0,M,,")).toLatin1());
        QCOMPARE(ggaOnly.timedWaypointCount, 0);
        QVERIFY(!ggaOnly.errorMessage.isEmpty());
    }

    void suuntoSml() {
        const QByteArray sml = samples::kSml;
        SuuntoSmlImporter importer;
        const auto r = run(importer, write(QStringLiteral("move.sml"), sml));
        QVERIFY(r->succeeded());
        QCOMPARE(r->route()->segments().size(), size_t(2));
        const auto w = allWaypoints(*r->route());
        QCOMPARE(w.size(), size_t(4));
        QCOMPARE(w[0]->time(), utc(2015, 6, 1, 8, 0, 1));
        QCOMPARE(w[1]->time(), utc(2015, 6, 1, 8, 0, 10));
        QCOMPARE(w[3]->time(), utc(2015, 6, 1, 8, 0, 22));
        QVERIFY(std::abs(w[0]->longLat().latitude() - 1.03 * 180.0 / M_PI) < 1e-9);
        QVERIFY(std::abs(w[0]->longLat().longitude() - 0.3141 * 180.0 / M_PI) < 1e-9);
        QCOMPARE(*w[0]->heartRate(), 120.0);
        QCOMPARE(*w[1]->heartRate(), 150.0);
        QCOMPARE(*w[0]->altitude(), 100.0);
        QCOMPARE(countLaps(*r->laps(), LapType::Lap), 1);
        QCOMPARE(countLaps(*r->laps(), LapType::Start), 2);
        for (const auto& l : *r->laps())
            if (l->lapType() == LapType::Lap) QCOMPARE(l->time(), utc(2015, 6, 1, 8, 0, 5));
    }

    void suuntoRR() {
        // Movescount-style XML without HR samples but with R-R data (500 ms -> 120 bpm).
        QByteArray xml = samples::kMovescountXmlHead;
        for (int i = 0; i < 20; i++) xml += "500 ";
        xml += "</Data></R-R></Move>";
        const auto a = SuuntoSmlImporter::parse(xml);
        QCOMPARE(a.timedWaypointCount, 2);
        const auto& w = a.segments[0]->waypoints();
        QCOMPARE(w[0]->time(), utc(2015, 6, 1, 8, 0, 2));
        QVERIFY(w[0]->heartRate().has_value());
        QCOMPARE(*w[0]->heartRate(), 120.0);
    }

    void pwx() {
        const QByteArray pwx = samples::kPwx;
        PwxImporter importer;
        const auto r = run(importer, write(QStringLiteral("workout.pwx"), pwx));
        QVERIFY(r->succeeded());
        const auto w = allWaypoints(*r->route());
        QCOMPARE(w.size(), size_t(5));
        QCOMPARE(w[0]->time(), utc(2016, 3, 1, 9, 0, 0));
        QCOMPARE(w[3]->time(), utc(2016, 3, 1, 9, 0, 15, 500));
        QCOMPARE(*w[1]->heartRate(), 110.0);  // carried over
        QCOMPARE(*w[2]->heartRate(), 140.0);
        QVERIFY(!w[2]->altitude().has_value());
        QCOMPARE(*w[4]->altitude(), 14.0);
        QCOMPARE(w[4]->longLat().latitude(), 59.0004);
        QCOMPARE(r->laps()->count(), 3);
        QCOMPARE(countLaps(*r->laps(), LapType::Lap), 1);
        for (const auto& l : *r->laps())
            if (l->lapType() == LapType::Lap) QCOMPARE(l->time(), utc(2016, 3, 1, 9, 0, 10));
    }

    void gzipRoundTrip() {
        QCOMPARE(CompressedFile::stripGzExtension(QStringLiteral("C:/a/track.gpx.gz")), QStringLiteral("C:/a/track.gpx"));
        QCOMPARE(CompressedFile::stripGzExtension(QStringLiteral("track.GZ")), QStringLiteral("track"));
        QCOMPARE(CompressedFile::stripGzExtension(QStringLiteral("track.gpx")), QStringLiteral("track.gpx"));
        const QByteArray plain = "not compressed";
        QVERIFY(!CompressedFile::isGzip(plain));
        QCOMPARE(CompressedFile::decompressIfGzip(plain), plain);
#ifndef FR_HAVE_MINIZ
        QSKIP("built without miniz");
#else
        QByteArray original;
        for (int i = 0; i < 5000; i++) original += QByteArray::number(i) + " some repetitive text\n";
        const QByteArray compressed = gzip(original);
        QVERIFY(CompressedFile::isGzip(compressed));
        QVERIFY(compressed.size() < original.size());
        QCOMPARE(CompressedFile::decompressIfGzip(compressed), original);
        // Multi-member stream
        QCOMPARE(CompressedFile::decompressIfGzip(gzip("abc") + gzip("def")), QByteArray("abcdef"));
        // Corrupt data
        QByteArray corrupt = compressed;
        corrupt[corrupt.size() - 6] = static_cast<char>(corrupt[corrupt.size() - 6] ^ 0x55);
        QVERIFY_THROWS_EXCEPTION(fr::Exception, CompressedFile::decompressIfGzip(corrupt));

        // Importer reads a gzip-compressed file transparently.
        IgcImporter importer;
        const auto r = run(importer, write(QStringLiteral("flight.igc.gz"),
                                           gzip("HFDTE010203\nB1200005906123N01801234EA0010000120\nB1200015906124N01801235EA0010000121\n")));
        QVERIFY(r->succeeded());
        QCOMPARE(allWaypoints(*r->route()).size(), size_t(2));
#endif
    }
};

QTEST_MAIN(NewFormatsTests)
#include "test_newformats.moc"
