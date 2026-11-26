// Tests for the route properties (fr::rp), the exporters (fr::exporters), LineGraph and ColorfulHistogram.
#include <QtTest>

#include "core/ApplicationSettings.h"
#include "core/ColorRange.h"
#include "core/ConvertUtil.h"
#include "core/JpegEncodingInfo.h"
#include "core/PngEncodingInfo.h"
#include "core/Strings.h"
#include "core/ColorfulHistogram.h"
#include "core/Document.h"
#include "core/DocumentSettings.h"
#include "core/ExternalRoutePropertyRetriever.h"
#include "core/LapCollection.h"
#include "core/LapType.h"
#include "core/LineGraph.h"
#include "core/Map.h"
#include "core/Route.h"
#include "core/RouteLineSettings.h"
#include "core/RouteSegment.h"
#include "core/Session.h"
#include "core/SessionCollection.h"
#include "core/SessionSettings.h"
#include "core/exporters/ExportRouteDataSettings.h"
#include "core/exporters/GpxExporter.h"
#include "core/exporters/ImageExporter.h"
#include "core/exporters/KmlExporter.h"
#include "core/exporters/KmlMultipleFilesExporter.h"
#include "core/exporters/RouteDataExporter.h"
#include "core/importers/GPXImporter.h"
#include "core/importers/ImportResult.h"
#include "core/numeric/DoubleScaleCreator.h"
#include "core/numeric/TimeConverter.h"
#include "core/numeric/TimeScaleCreator.h"
#include "core/routeproperties/RouteProperties.h"
#include "core/routeproperties/RoutePropertyCacheManager.h"
#include "core/routeproperties/RoutePropertyTypes.h"
#include "io/QuickRouteJpegExtensionData.h"

#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QPainter>
#include <QXmlStreamReader>

#ifdef FR_HAVE_MINIZ
#include <miniz.h>
#endif

using namespace fr;

namespace {
QString testFile(const QString& name) { return QDir(QStringLiteral(FR_TESTDATA_DIR)).filePath(name); }

QString outDir() {
    const QString dir = QDir::temp().filePath(QStringLiteral("fr_test_rpexp"));
    QDir().mkpath(dir);
    return dir;
}

bool isFiniteValue(const rp::RoutePropertyValue& v) {
    if (auto d = std::get_if<double>(&v)) return std::isfinite(*d);
    return true;
}
}  // namespace

class RpExpTests : public QObject {
    Q_OBJECT

    DocumentPtr document_;
    SessionPtr session_;
    std::vector<ParameterizedLocation> lapPLs_;

private slots:
    void initTestCase() {
        const QString path = testFile(QStringLiteral("choceň.gpx"));
        if (!QFile::exists(path)) QSKIP("no GPX test data");
        importers::GPXImporter importer;
        importer.setFileName(path);
        importer.import();
        QVERIFY(importer.importResult()->succeeded());
        RoutePtr route = importer.importResult()->route();
        const DateTime t0 = route->firstWaypoint()->time();
        const DateTime t1 = route->lastWaypoint()->time();
        const TimeSpan total = t1 - t0;
        auto laps = std::make_shared<LapCollection>();
        laps->add(std::make_shared<Lap>(t0, LapType::Start));
        laps->add(std::make_shared<Lap>(t0 + TimeSpan(total.ticks() / 3), LapType::Lap));
        laps->add(std::make_shared<Lap>(t0 + TimeSpan(2 * total.ticks() / 3), LapType::Lap));
        laps->add(std::make_shared<Lap>(t1, LapType::Stop));
        QImage blank(2000, 2000, QImage::Format_ARGB32);
        blank.fill(QColor(250, 250, 240));
        auto map = std::make_shared<Map>(blank);
        document_ = std::make_shared<Document>(map, route, laps, std::make_shared<DocumentSettings>());
        document_->initialize();
        session_ = (*document_->sessions())[0];
        // (the UI sets this when a document is created, like CreateNewForm in the original)
        document_->setProjectionOrigin(session_->projectionOrigin());
        for (const LapPtr& lap : *session_->laps()) {
            const OptPL pl = session_->route()->getParameterizedLocationFromTime(lap->time());
            QVERIFY(pl.has_value());
            lapPLs_.push_back(*pl);
        }
        QCOMPARE(static_cast<int>(lapPLs_.size()), 4);
    }

    void registry() {
        QCOMPARE(static_cast<int>(rp::RoutePropertyTypes::all().size()), 74);
        QVERIFY(rp::RoutePropertyTypes::find("AverageRoutePace"));
        QCOMPARE(rp::RoutePropertyTypes::find("AverageRoutePace")->routeFromStartPropertyType, QString("AverageRoutePaceFromStart"));
        QVERIFY(rp::RoutePropertyTypes::isSpan("ElapsedTime"));
        QVERIFY(rp::RoutePropertyTypes::isFromStart("ElapsedTimeFromStart"));
        QVERIFY(rp::RoutePropertyTypes::isMomentaneous("LapNumber"));
        QCOMPARE(rp::RoutePropertyTypes::displayName("LapNumber"), Strings::RoutePropertyName_LapNumber());
        QCOMPARE(rp::RoutePropertyTypes::displayName("CircleTime"), QString("CircleTime"));
        // every type persisted in the settings must be registered
        for (const auto& t : ApplicationSettings::availableLapPropertyTypes()) QVERIFY2(rp::RoutePropertyTypes::exists(t.routePropertyType), qPrintable(t.routePropertyType));
        for (const auto& t : ApplicationSettings::availableMomentaneousInfoPropertyTypes())
            QVERIFY2(rp::RoutePropertyTypes::exists(t.routePropertyType), qPrintable(t.routePropertyType));
        for (const auto& t : exporters::ExportRouteDataSettings::availableRoutePropertyTypes()) QVERIFY(rp::RoutePropertyTypes::exists(t.routePropertyType));
    }

    void allPropertiesForLaps() {
        if (!session_) QSKIP("no data");
        const auto retriever = ExternalRoutePropertyRetriever(session_->settings()).delegate();
        auto cache = std::make_shared<rp::RoutePropertyCacheManager>();
        for (size_t i = 1; i < lapPLs_.size(); i++) {
            const rp::RouteLocations span(lapPLs_[i - 1], lapPLs_[i]);
            const rp::RouteLocations fromStart{OptPL(lapPLs_[i])};
            for (const auto& info : rp::RoutePropertyTypes::all()) {
                const rp::RouteLocations& loc = info.kind == rp::RoutePropertyKind::Span ? span : fromStart;
                const rp::RoutePropertyPtr p = info.create(session_, loc, retriever);
                QVERIFY(p);
                QCOMPARE(p->typeName(), info.name);
                if (info.kind == rp::RoutePropertyKind::FromStart) p->setCacheManager(cache);
                const auto& v = p->value();
                QVERIFY2(isFiniteValue(v), qPrintable(info.name));
                const QString s = p->toString();
                QVERIFY2(!p->containsValue() || !s.isEmpty() || info.kind == rp::RoutePropertyKind::Blank, qPrintable(info.name));
                (void)p->maxWidthString();
                const rp::RoutePropertyPtr p2 = info.create(session_, loc, retriever);
                if (info.name != "Location" && info.kind != rp::RoutePropertyKind::Blank)
                    QVERIFY2(p->compareTo(p2.get()) == 0, qPrintable(info.name));
                if (i == lapPLs_.size() - 1) qDebug().noquote() << info.name << "=" << s << "| max:" << p->maxWidthString();
            }
        }
    }

    void plausibleValues() {
        if (!session_) QSKIP("no data");
        const auto r = ExternalRoutePropertyRetriever(session_->settings()).delegate();
        double distanceSum = 0.0;
        TimeSpan timeSum;
        for (size_t i = 1; i < lapPLs_.size(); i++) {
            const double d = rp::toDouble(std::make_shared<rp::RouteDistance>(session_, lapPLs_[i - 1], lapPLs_[i], r)->value());
            const TimeSpan t = rp::toTimeSpan(std::make_shared<rp::ElapsedTime>(session_, lapPLs_[i - 1], lapPLs_[i], r)->value());
            const TimeSpan pace = rp::toTimeSpan(std::make_shared<rp::AverageRoutePace>(session_, lapPLs_[i - 1], lapPLs_[i], r)->value());
            QVERIFY(d > 0.0);
            QVERIFY(t > TimeSpan());
            QVERIFY2(std::abs(pace.totalSeconds() - t.totalSeconds() / (d / 1000.0)) < 1.0, qPrintable(pace.toString()));
            const double sl = rp::toDouble(std::make_shared<rp::StraightLineDistance>(session_, lapPLs_[i - 1], lapPLs_[i], r)->value());
            QVERIFY2(sl > 0.0 && sl <= d + 1.0, qPrintable(QString::number(sl)));
            const auto lapNo = std::make_shared<rp::LapNumber>(session_, lapPLs_[i], r);
            QCOMPARE(rp::toInt(lapNo->value()), static_cast<int>(i));
            distanceSum += d;
            timeSum += t;
        }
        const ParameterizedLocation last = session_->route()->lastPL();
        const double total = rp::toDouble(std::make_shared<rp::RouteDistanceFromStart>(session_, last, r)->value());
        QVERIFY2(std::abs(total - distanceSum) < 0.01, qPrintable(QString::number(total) + " " + QString::number(distanceSum)));
        const TimeSpan totalTime = rp::toTimeSpan(std::make_shared<rp::ElapsedTimeFromStart>(session_, last, r)->value());
        QCOMPARE(totalTime, timeSum);
        QCOMPARE(totalTime, session_->route()->lastWaypoint()->time() - session_->route()->firstWaypoint()->time());
        // ascent with and without the incremental cache
        auto cache = std::make_shared<rp::RoutePropertyCacheManager>();
        double cachedAscent = 0.0;
        for (const auto& pl : lapPLs_) {
            auto a = std::make_shared<rp::AscentFromStart>(session_, pl, r);
            a->setCacheManager(cache);
            cachedAscent = rp::toDouble(a->value());
        }
        const double ascent = rp::toDouble(std::make_shared<rp::Ascent>(session_, ParameterizedLocation::start(), last, r)->value());
        QVERIFY2(std::abs(cachedAscent - ascent) < 1e-6, qPrintable(QString::number(cachedAscent) + " " + QString::number(ascent)));
        // formats
        const auto distProp = std::make_shared<rp::RouteDistanceFromStart>(session_, last, r);
        QVERIFY(!distProp->toString().contains('.') || QLocale().decimalPoint() == '.');
        QCOMPARE(std::make_shared<rp::BlankRouteProperty>()->toString(), QString(""));
    }

    void exportGpx() {
        if (!session_) QSKIP("no data");
        QFile f(QDir(outDir()).filePath("export.gpx"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        exporters::GpxExporter(session_, &f).exportGpx();
        f.close();
        QVERIFY(f.open(QIODevice::ReadOnly));
        QXmlStreamReader xml(&f);
        int trkpts = 0, wpts = 0, splits = 0;
        while (!xml.atEnd()) {
            if (xml.readNext() == QXmlStreamReader::StartElement) {
                if (xml.name() == QLatin1String("trkpt")) trkpts++;
                if (xml.name() == QLatin1String("wpt")) wpts++;
                if (xml.name() == QLatin1String("split")) splits++;
            }
        }
        QVERIFY(!xml.hasError());
        int count = 0;
        for (const auto& s : session_->route()->segments()) count += static_cast<int>(s->waypoints().size());
        QCOMPARE(trkpts, count);
        QCOMPARE(wpts, 2);
        QCOMPARE(splits, 4);
    }

    void exportRouteData() {
        if (!session_) QSKIP("no data");
        QBuffer buffer;
        buffer.open(QIODevice::WriteOnly);
        exporters::RouteDataExporter e(session_, &buffer);
        e.settings()->setSamplingInterval(TimeSpan(0, 0, 10));
        e.exportRouteData();
        const QByteArray data = buffer.data();
        QFile out(QDir(outDir()).filePath("routedata.xml"));
        out.open(QIODevice::WriteOnly);
        out.write(data);
        QVERIFY(data.contains("<Sample "));
        QVERIFY(data.contains("routeDistanceFromStart=\""));
        QVERIFY(data.contains("pace=\""));
        QVERIFY(data.contains("time=\""));
        // settings JSON round trip
        const QJsonObject o = e.settings()->toJson();
        const auto s2 = exporters::ExportRouteDataSettings::fromJson(o);
        QCOMPARE(s2->samplingInterval(), TimeSpan(0, 0, 10));
        QCOMPARE(s2->routePropertyTypes().size(), e.settings()->routePropertyTypes().size());
    }

    void exportImages() {
        if (!session_) QSKIP("no data");
        for (const bool jpeg : {false, true}) {
            QBuffer buffer;
            buffer.open(QIODevice::WriteOnly);
            exporters::ImageExporter ie(document_, &buffer);
            ie.properties()->setPercentualSize(0.5);
            if (jpeg) ie.properties()->setEncodingInfo(std::make_shared<JpegEncodingInfo>(0.8));
            else ie.properties()->setEncodingInfo(std::make_shared<PngEncodingInfo>());
            // color range scale
            auto crp = std::make_shared<exporters::ColorRangeProperties>();
            const auto rls = ie.properties()->sessionSettings()->routeLineSettingsCollection().at(WaypointAttribute::Pace);
            crp->setScaleCreator(std::make_shared<numeric::TimeScaleCreator>(rls->colorRange()->startValue(), rls->colorRange()->endValue(), 10, false));
            crp->setNumericConverter(std::make_shared<numeric::TimeConverter>(numeric::TimeConverter::TimeConverterType::ElapsedTime));
            crp->setScaleCaption("Pace");
            crp->setScaleUnit("min/km");
            ie.properties()->setColorRangeProperties(crp);
            try {
                ie.exportImage();
            } catch (const std::exception& e) {
                QFAIL(e.what());
            }
            const QByteArray bytes = buffer.data();
            QVERIFY(bytes.size() > 1000);
            QFile out(QDir(outDir()).filePath(jpeg ? "export.jpg" : "export.png"));
            out.open(QIODevice::WriteOnly);
            out.write(bytes);
            const QImage decoded = QImage::fromData(bytes);
            QCOMPARE(decoded.size(), ie.image().size());
            QCOMPARE(ie.mapBounds(), QRect(1, 66, 1000, 1000));
            if (jpeg) {
                const auto ext = io::QuickRouteJpegExtensionData::fromJpegBytes(bytes);
                QVERIFY(ext);
                QCOMPARE(ext->mapLocationAndSizeInPixels(), QRect(1, 66, 1000, 1000));
                QVERIFY(ext->sessions() && ext->sessions()->count() == 1);
            }
        }
    }

    void exportKmz() {
#ifndef FR_HAVE_MINIZ
        QSKIP("no miniz");
#else
        if (!session_) QSKIP("no data");
        auto ie = std::make_shared<exporters::ImageExporter>(document_);
        ie->properties()->setPercentualSize(0.5);
        QBuffer buffer;
        buffer.open(QIODevice::WriteOnly);
        exporters::KmlExporter kml(document_, ie, &buffer);
        auto props = std::make_shared<exporters::KmlProperties>();
        props->setRouteType(exporters::KmlExportRouteType::ColorCoded);
        props->setReplayType(exporters::KmlExportReplayType::ColorCoded);
        props->setReplayTimeInterval(TimeSpan(0, 0, 30));
        kml.setKmlProperties(props);
        kml.exportKmz();
        const QByteArray kmz = buffer.data();
        QFile out(QDir(outDir()).filePath("export.kmz"));
        out.open(QIODevice::WriteOnly);
        out.write(kmz);
        mz_zip_archive zip{};
        QVERIFY(mz_zip_reader_init_mem(&zip, kmz.constData(), static_cast<size_t>(kmz.size()), 0));
        const int docIndex = mz_zip_reader_locate_file(&zip, "doc.kml", nullptr, 0);
        const int mapIndex = mz_zip_reader_locate_file(&zip, "o0.jpeg", nullptr, 0);
        QVERIFY(docIndex >= 0);
        QVERIFY(mapIndex >= 0);
        QVERIFY(mz_zip_reader_locate_file(&zip, "files/i0.png", nullptr, 0) >= 0);
        size_t size = 0;
        void* p = mz_zip_reader_extract_to_heap(&zip, static_cast<mz_uint>(docIndex), &size, 0);
        const QByteArray doc(static_cast<const char*>(p), static_cast<qsizetype>(size));
        mz_free(p);
        p = mz_zip_reader_extract_to_heap(&zip, static_cast<mz_uint>(mapIndex), &size, 0);
        const QImage mapImage = QImage::fromData(QByteArray(static_cast<const char*>(p), static_cast<qsizetype>(size)));
        mz_free(p);
        mz_zip_reader_end(&zip);
        QVERIFY(!mapImage.isNull());
        QVERIFY(doc.contains("<GroundOverlay>"));
        QVERIFY(doc.contains("<LatLonBox>"));
        QVERIFY(doc.contains("<LineString>"));
        QVERIFY(doc.contains("<TimeSpan>"));
        QXmlStreamReader xml(doc);
        while (!xml.atEnd()) xml.readNext();
        QVERIFY2(!xml.hasError(), qPrintable(xml.errorString()));
        // settings JSON round trip
        const auto props2 = exporters::KmlProperties::fromJson(props->toJson());
        QCOMPARE(props2->routeType(), exporters::KmlExportRouteType::ColorCoded);
        QVERIFY(props2->routeLineStyle()->equals(*props->routeLineStyle()));
        QCOMPARE(props2->replayTails().size(), size_t(1));
        const auto mfp = exporters::KmlMultipleFileExporterProperties::fromJson(exporters::KmlMultipleFileExporterProperties().toJson());
        QCOMPARE(mfp->colors().size(), size_t(8));
#endif
    }

    void exportKmzMultipleFiles() {
#ifndef FR_HAVE_MINIZ
        QSKIP("no miniz");
#else
        const QStringList files{testFile("kamensky_h16c.qrt"), testFile("nimshausovi_1d.qrt")};
        if (!QFile::exists(files[0]) || !QFile::exists(files[1])) QSKIP("no qrt test data");
        auto mfp = std::make_shared<exporters::KmlMultipleFileExporterProperties>();
        mfp->setIncludeReplay(true);
        exporters::KmlMultipleFilesExporter e(files, mfp);
        QCOMPARE(e.invalidFileNames().size(), 0);
        QBuffer buffer;
        buffer.open(QIODevice::WriteOnly);
        e.exportKmz(&buffer);
        QVERIFY(buffer.data().size() > 1000);
#endif
    }

    void lineGraphAndHistogram() {
        if (!session_) QSKIP("no data");
        LineGraph lg;
        lg.setSession(session_);
        lg.setStartPL(ParameterizedLocation::start());
        lg.setEndPL(session_->route()->lastPL());
        lg.setXAxisAttribute(DomainAttribute::Distance);
        lg.setYAxisAttribute(WaypointAttribute::Pace);
        lg.setXAxisCaption("Distance (m)");
        lg.setYAxisCaption("Pace (min/km)");
        lg.calculate();
        QVERIFY(!lg.pointsList().empty());
        QVERIFY(lg.xAxisMaxValue() > lg.xAxisMinValue());
        lg.setYAxisMinValue(180);
        lg.setYAxisMaxValue(900);
        lg.setYAxisNumericConverter(std::make_shared<numeric::TimeConverter>(numeric::TimeConverter::TimeConverterType::ElapsedTime));
        lg.setYAxisScaleCreator(std::make_shared<numeric::TimeScaleCreator>(180.0, 900.0, 8, false));
        QImage image(800, 300, QImage::Format_ARGB32_Premultiplied);
        image.fill(QColor(240, 240, 240));
        {
            QPainter p(&image);
            lg.draw(p, QRectF(0, 0, 800, 300));
        }
        image.save(QDir(outDir()).filePath("linegraph.png"));
        QVERIFY(lg.graphDrawingRectangle().width() > 600);
        const double y = lg.getYValueFromXValue((lg.xAxisMinValue() + lg.xAxisMaxValue()) / 2);
        QVERIFY(y > 0);
        QCOMPARE(lg.xToValue(lg.graphDrawingRectangle().left()), lg.xAxisMinValue());

        ColorfulHistogram h;
        std::vector<double> data;
        for (const auto& s : session_->route()->segments())
            for (const auto& w : s->waypoints())
                data.push_back(ConvertUtil::toPace(w->attributes().at(WaypointAttribute::Speed).value_or(0.0)).totalSeconds());
        h.setHistogramData(data);
        h.setStartValue(180);
        h.setEndValue(900);
        h.setBinWidth(30);
        h.setIncludeOutOfRangeValues(true);
        h.setColorRange(session_->settings()->routeLineSettingsCollection().at(WaypointAttribute::Pace)->colorRange());
        h.setXAxisScaleCreator(std::make_shared<numeric::TimeScaleCreator>(180.0, 900.0, 10, false));
        h.setXAxisNumericConverter(std::make_shared<numeric::TimeConverter>(numeric::TimeConverter::TimeConverterType::ElapsedTime));
        h.setXAxisCaption("Pace");
        h.setYAxisCaption("Share");
        QImage himage(500, 250, QImage::Format_ARGB32_Premultiplied);
        {
            QPainter p(&himage);
            h.draw(p, QRectF(0, 0, 500, 250));
        }
        himage.save(QDir(outDir()).filePath("histogram.png"));
        qDebug() << "output in" << outDir();
    }

};

QTEST_MAIN(RpExpTests)
#include "test_rpexp.moc"
