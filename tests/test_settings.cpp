// Settings / gradient / marker / numeric tests.
#include <QtTest>

#include <QBuffer>
#include <QImage>
#include <QPainter>
#include <QTemporaryDir>

#include "core/ApplicationSettings.h"
#include "core/CircleDrawer.h"
#include "core/ColorRange.h"
#include "core/CommonUtil.h"
#include "core/DiscAndCircleDrawer.h"
#include "core/DiscDrawer.h"
#include "core/DocumentSettings.h"
#include "core/Gradient.h"
#include "core/GradientColorEntry.h"
#include "core/GraphicsUtil.h"
#include "core/JpegEncodingInfo.h"
#include "core/PngEncodingInfo.h"
#include "core/RouteLineSettings.h"
#include "core/SessionPerson.h"
#include "core/SessionSettings.h"
#include "core/TiffEncodingInfo.h"
#include "core/numeric/DoubleScaleCreator.h"
#include "core/numeric/IntConverter.h"
#include "core/numeric/IntScaleCreator.h"
#include "core/numeric/TimeConverter.h"
#include "core/numeric/TimeScaleCreator.h"

using namespace fr;
using namespace fr::numeric;

namespace {
QImage newImage(int w, int h) {
    QImage img(w, h, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    return img;
}
}  // namespace

class SettingsTests : public QObject {
    Q_OBJECT
private slots:
    void defaultSessionSettings() {
        SessionSettings s;
        QCOMPARE(s.circleTimeRadius(), 45.0);
        QCOMPARE(s.smoothingIntervals().size(), size_t(6));
        QCOMPARE(s.smoothingIntervals().at(WaypointAttribute::Altitude), Interval(-10.0, 10.0));
        QCOMPARE(s.smoothingIntervals().at(WaypointAttribute::DirectionDeviationToNextLap), Interval(-2.5, 2.5));
        QCOMPARE(s.routeLineSettingsCollection().size(), size_t(6));
        QCOMPARE(s.markerDrawers().size(), size_t(7));

        const auto& pace = s.routeLineSettingsCollection().at(WaypointAttribute::Pace);
        QCOMPARE(pace->width(), 6.0);
        QCOMPARE(pace->maskWidth(), 1.5);
        QVERIFY(pace->maskVisible());
        QCOMPARE(pace->maskColor(), QColor(0, 0, 0, 160));
        QCOMPARE(pace->colorRange()->startValue(), 210.0);
        QCOMPARE(pace->colorRange()->endValue(), 600.0);
        QCOMPARE(pace->colorRange()->gradient()->name(), QString("Pace"));
        QCOMPARE(pace->monochromeColor(), QColor(255, 0, 0, 255));  // FastRoute: the adjust-route line is opaque red by default
        QCOMPARE(pace->monochromeWidth(), 9.0);

        const auto& hr = s.routeLineSettingsCollection().at(WaypointAttribute::HeartRate);
        QCOMPARE(hr->maskColor(), QColor(139, 0, 0, 160));
        QCOMPARE(hr->colorRange()->startValue(), 120.0);
        const auto& ddev = s.routeLineSettingsCollection().at(WaypointAttribute::DirectionDeviationToNextLap);
        QCOMPARE(ddev->maskWidth(), 2.0);
        QCOMPARE(ddev->monochromeWidth(), 10.0);

        auto start = std::dynamic_pointer_cast<CircleDrawer>(s.markerDrawers().at(MarkerType::Start));
        QVERIFY(start);
        QCOMPARE(start->color(), QColor(255, 0, 64, 192));
        QCOMPARE(start->radius(), 12.0);
        QCOMPARE(start->lineWidth(), 3.0);
        auto hover = std::dynamic_pointer_cast<DiscAndCircleDrawer>(s.markerDrawers().at(MarkerType::MouseHover));
        QVERIFY(hover);
        QCOMPARE(hover->innerRadius(), 4.0);
        QCOMPARE(hover->outerRadius(), 6.0);
        QVERIFY(std::dynamic_pointer_cast<DiscDrawer>(s.markerDrawers().at(MarkerType::Handle)));
    }

    void faintDefaultColorsAreReplaced() {
        const auto entries = [](const RouteLineSettingsPtr& rls) -> std::vector<GradientColorEntryPtr>& { return rls->colorRange()->gradient()->colorEntries(); };
        const auto makeFaint = [&](const RouteLineSettingsPtr& rls) {
            for (const auto& e : entries(rls))
                if (e->color().alpha() != 0) e->setColor(colorFromArgb(128, e->color()));
        };
        SessionSettings s;
        auto& lines = s.routeLineSettingsCollection();
        for (const auto& [attribute, rls] : lines) makeFaint(rls);
        lines.at(WaypointAttribute::Pace)->setWidth(3.0);
        lines.at(WaypointAttribute::Pace)->colorRange()->setEndValue(900.0);
        // What the user picked stays: a color, an opacity.
        entries(lines.at(WaypointAttribute::Speed))[0]->setColor(QColor(1, 2, 3, 128));
        lines.at(WaypointAttribute::Altitude)->setAlphaAdjustment(-0.5);

        const auto check = [&](const SessionSettings& settings) {
            const auto& r = settings.routeLineSettingsCollection();
            QCOMPARE(entries(r.at(WaypointAttribute::Pace))[0]->color(), QColor(0, 128, 0, 179));
            QCOMPARE(entries(r.at(WaypointAttribute::Pace))[2]->color(), QColor(255, 0, 0, 179));
            QCOMPARE(r.at(WaypointAttribute::Pace)->width(), 3.0);
            QCOMPARE(r.at(WaypointAttribute::Pace)->colorRange()->endValue(), 900.0);
            QCOMPARE(entries(r.at(WaypointAttribute::MapReadingDuration))[0]->color().alpha(), 0);
            QCOMPARE(entries(r.at(WaypointAttribute::MapReadingDuration))[1]->color(), QColor(255, 128, 128, 179));
            QCOMPARE(entries(r.at(WaypointAttribute::Speed))[0]->color(), QColor(1, 2, 3, 128));
            QCOMPARE(entries(r.at(WaypointAttribute::Speed))[1]->color().alpha(), 128);
            QCOMPARE(entries(r.at(WaypointAttribute::Altitude))[0]->color().alpha(), 128);
        };
        const SessionSettingsPtr loaded = SessionSettings::fromJson(s.toJson());  // the settings saved by an older version
        check(*loaded);
        s.replaceFaintDefaultColors();
        check(s);

        // The solid defaults of a development build.
        SessionSettings solid;
        const auto& pace = solid.routeLineSettingsCollection().at(WaypointAttribute::Pace);
        for (const auto& e : entries(pace)) e->setColor(colorFromArgb(255, e->color()));
        pace->setMaskColor(QColor(0, 0, 0));
        solid.replaceFaintDefaultColors();
        QCOMPARE(entries(pace)[0]->color(), QColor(0, 128, 0, 179));
        QCOMPARE(pace->maskColor(), QColor(0, 0, 0, 160));
    }

    void legacySmoothingIntervals() {
        SessionSettings s;
        s.setSpeedSmoothingInterval(Interval(-3.0, 3.0));
        s.setSmoothingIntervalsNull();
        QCOMPARE(s.smoothingIntervals().at(WaypointAttribute::Speed), Interval(-3.0, 3.0));
        QCOMPARE(s.smoothingIntervals().at(WaypointAttribute::Pace), Interval(-3.0, 3.0));
        QCOMPARE(s.smoothingIntervals().at(WaypointAttribute::Altitude), Interval(-10.0, 10.0));
    }

    void defaultDocumentSettings() {
        DocumentSettings d;
        QVERIFY(d.defaultSessionSettings());
        QCOMPARE(d.colorRangeIntervalSliderSettings().at(WaypointAttribute::HeartRate)->minValue(), 100.0);
        QCOMPARE(d.colorRangeIntervalSliderSettings().at(WaypointAttribute::HeartRate)->maxValue(), 200.0);
        QCOMPARE(d.lapHistogramSettings().at(WaypointAttribute::Speed)->binWidth(), 0.5);
        QCOMPARE(d.lapHistogramSettings().size(), size_t(6));
    }

    void gradientAndColorRange() {
        SessionSettings s;
        const auto& cr = s.routeLineSettingsCollection().at(WaypointAttribute::Pace)->colorRange();
        QCOMPARE(cr->getColor(100.0), QColor(0, 128, 0, 179));    // below start -> first color
        QCOMPARE(cr->getColor(1000.0), QColor(255, 0, 0, 179));   // above end -> last color
        QCOMPARE(cr->getColor(405.0), QColor(255, 255, 0, 179));  // location 0.5 -> yellow
        // location 0.25: R=(int)(0.5*255)=127, G=128+(int)(0.5*127)=191, B=0
        QCOMPARE(cr->getColor(307.5), QColor(127, 191, 0, 179));
        // discrete steps: 3 steps over 210..600 -> value 250 is in step 0 -> centre value 275
        QCOMPARE(cr->getColor(250.0, 3), cr->getColor(275.0));
        QCOMPARE(cr->getColor(599.0, 3), cr->getColor(535.0));

        Gradient g;  // white -> black
        QCOMPARE(g.getColor(0.5), QColor(128, 128, 128));  // 255 + (int)(0.5 * -255) = 128
        g.addColor(QColor(255, 0, 0), 0.5);
        QCOMPARE(g.getColor(0.5), QColor(255, 0, 0));
        QVERIFY_THROWS_EXCEPTION(fr::Exception, g.addColor(QColor(0, 0, 0), 1.5));

        Gradient same(QColor(255, 255, 255), QColor(0, 0, 0));
        QVERIFY(Gradient().equals(same));
        QVERIFY(!g.equals(same));

        int calls = 0;
        cr->startValueChanged.connect([&](ColorRange* sender) {
            QCOMPARE(sender, cr.get());
            calls++;
        });
        cr->setStartValue(200.0);
        QCOMPARE(calls, 1);
    }

    void graphicsUtil() {
        QCOMPARE(GraphicsUtil::alphaAdjustColor(QColor(1, 2, 3, 128), 0.5).alpha(), 191);
        QCOMPARE(GraphicsUtil::alphaAdjustColor(QColor(1, 2, 3, 128), -0.5).alpha(), 64);
        QCOMPARE(GraphicsUtil::alphaAdjustColor(QColor(1, 2, 3, 128), 0.0).alpha(), 128);
        QCOMPARE(GraphicsUtil::combineColors({QColor(0, 0, 0, 0), QColor(255, 255, 255, 255)}), QColor(128, 128, 128, 128));
    }

    void gradientDraw() {
        Gradient g;
        QImage img = newImage(101, 10);
        {
            QPainter p(&img);
            g.draw(p, QRect(0, 0, 100, 10), 0.0, 1.0, Gradient::Direction::Horizontal);
        }
        QCOMPARE(QColor(img.pixel(0, 5)), QColor(255, 255, 255));
        QCOMPARE(QColor(img.pixel(100, 5)), QColor(0, 0, 0));
        QCOMPARE(qRed(img.pixel(50, 5)), 128);
        QImage cb = newImage(20, 20);
        {
            QPainter p(&cb);
            Gradient::fillCheckerboardRectangle(p, QRect(0, 0, 20, 20), 5);
        }
        QCOMPARE(QColor(cb.pixel(1, 1)), QColor(211, 211, 211));
        QCOMPARE(QColor(cb.pixel(6, 1)), QColor(255, 255, 255));
        QCOMPARE(QColor(cb.pixel(1, 6)), QColor(255, 255, 255));
    }

    void deepCopy() {
        DocumentSettings d;
        auto c = d.copy();
        auto& paceOrig = d.defaultSessionSettings()->routeLineSettingsCollection().at(WaypointAttribute::Pace);
        auto& paceCopy = c->defaultSessionSettings()->routeLineSettingsCollection().at(WaypointAttribute::Pace);
        QVERIFY(paceOrig != paceCopy);
        QVERIFY(paceOrig->colorRange() != paceCopy->colorRange());
        QVERIFY(paceOrig->colorRange()->gradient() != paceCopy->colorRange()->gradient());
        paceCopy->colorRange()->setStartValue(1.0);
        paceCopy->colorRange()->gradient()->colorEntries()[0]->setColor(QColor(1, 2, 3));
        paceCopy->setWidth(99.0);
        std::dynamic_pointer_cast<CircleDrawer>(c->defaultSessionSettings()->markerDrawers().at(MarkerType::Start))->setRadius(50.0);
        c->lapHistogramSettings().at(WaypointAttribute::Pace)->setBinWidth(77.0);
        c->colorRangeIntervalSliderSettings().at(WaypointAttribute::Pace)->setMaxValue(77.0);
        c->defaultSessionSettings()->setCircleTimeRadius(10.0);

        QCOMPARE(paceOrig->colorRange()->startValue(), 210.0);
        QCOMPARE(paceOrig->colorRange()->gradient()->colorEntries()[0]->color(), QColor(0, 128, 0, 179));
        QCOMPARE(paceOrig->width(), 6.0);
        QCOMPARE(std::dynamic_pointer_cast<CircleDrawer>(d.defaultSessionSettings()->markerDrawers().at(MarkerType::Start))->radius(), 12.0);
        QCOMPARE(d.lapHistogramSettings().at(WaypointAttribute::Pace)->binWidth(), 10.0);
        QCOMPARE(d.colorRangeIntervalSliderSettings().at(WaypointAttribute::Pace)->maxValue(), 600.0);
        QCOMPARE(d.defaultSessionSettings()->circleTimeRadius(), 45.0);
    }

    void applicationSettingsJsonRoundTrip() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString fileName = dir.filePath("sub/settings.json");

        ApplicationSettings a;
        a.setHistogramHeight(150);
        a.setWindowSize(QSize(1024, 768));
        a.setDatabaseFolder("C:/databáze");
        a.setWindowLocation(QPoint(10, 20));
        a.setWindowState(FormWindowState::Maximized);
        a.setUiCulture("sv-SE");
        a.setAutoAdjustColorRangeInterval(false);
        a.setExportImageQuality(0.65);
        a.addRecentDocumentFileName("C:/a.qrt");
        a.addRecentDocumentFileName("C:/b.qrt");
        a.addRecentDocumentFileName("c:/A.QRT");  // case-insensitive duplicate moves to top
        a.initialFolders()[ApplicationSettings::FileDialogType::ImportRoute] = "C:/routes";
        auto person = std::make_shared<SessionPerson>();
        person->setName("Anna");
        person->setClub("OK Linne");
        person->setId(7);
        a.addRecentPerson(person);
        a.lapPropertyTypes()[1].selected = false;
        QJsonObject kml;
        kml["routeLineWidth"] = 4.5;
        a.setExportKmlPropertiesJson(kml);
        auto ss = a.defaultDocumentSettings()->defaultSessionSettings();
        ss->routeLineSettingsCollection().at(WaypointAttribute::Speed)->colorRange()->setEndValue(25.0);
        ss->routeLineSettingsCollection().at(WaypointAttribute::Speed)->setAlphaAdjustment(-0.25);
        ss->smoothingIntervals()[WaypointAttribute::HeartRate] = Interval(-5.0, 5.0);
        std::dynamic_pointer_cast<DiscDrawer>(ss->markerDrawers().at(MarkerType::Handle))->setColor(QColor(10, 20, 30, 40));

        QVERIFY(a.save(fileName));
        auto b = ApplicationSettings::load(fileName);
        QVERIFY(b);
        QCOMPARE(b->histogramHeight(), 150);
        QCOMPARE(b->windowSize(), QSize(1024, 768));
        QCOMPARE(b->databaseFolder(), QString("C:/databáze"));
        QCOMPARE(b->windowLocation(), QPoint(10, 20));
        QCOMPARE(b->windowState(), FormWindowState::Maximized);
        QCOMPARE(b->uiCulture(), QString("sv-SE"));
        QCOMPARE(b->autoAdjustColorRangeInterval(), false);
        QCOMPARE(b->exportImageQuality(), 0.65);
        QCOMPARE(b->recentDocumentFileNames().size(), size_t(2));
        QCOMPARE(b->recentDocumentFileNames()[0], QString("c:/A.QRT"));
        QCOMPARE(b->initialFolders().at(ApplicationSettings::FileDialogType::ImportRoute), QString("C:/routes"));
        QCOMPARE(b->recentPersons().size(), size_t(1));
        QCOMPARE(b->recentPersons()[0]->club(), QString("OK Linne"));
        QCOMPARE(b->recentPersons()[0]->id(), 7u);
        QCOMPARE(b->lapPropertyTypes().size(), ApplicationSettings::availableLapPropertyTypes().size());
        QCOMPARE(b->lapPropertyTypes()[1].selected, false);
        QCOMPARE(b->exportKmlPropertiesJson().value("routeLineWidth").toDouble(), 4.5);
        auto bs = b->defaultDocumentSettings()->defaultSessionSettings();
        QCOMPARE(bs->routeLineSettingsCollection().at(WaypointAttribute::Speed)->colorRange()->endValue(), 25.0);
        QCOMPARE(bs->routeLineSettingsCollection().at(WaypointAttribute::Speed)->alphaAdjustment(), -0.25);
        QCOMPARE(bs->routeLineSettingsCollection().at(WaypointAttribute::Speed)->colorRange()->gradient()->name(), QString("Speed"));
        QCOMPARE(bs->smoothingIntervals().at(WaypointAttribute::HeartRate), Interval(-5.0, 5.0));
        QCOMPARE(std::dynamic_pointer_cast<DiscDrawer>(bs->markerDrawers().at(MarkerType::Handle))->color(), QColor(10, 20, 30, 40));
        // untouched default survives the round trip
        QCOMPARE(bs->routeLineSettingsCollection().at(WaypointAttribute::Altitude)->maskColor(), QColor(165, 42, 42, 160));

        // missing keys -> defaults; missing file -> defaults
        auto e = ApplicationSettings::fromJson(QJsonObject());
        QCOMPARE(e->histogramHeight(), 120);
        QCOMPARE(e->exportImagePercentualImageSize(), 1.0);
        QCOMPARE(e->defaultDocumentSettings()->defaultSessionSettings()->routeLineSettingsCollection().size(), size_t(6));
        QCOMPARE(ApplicationSettings::load(dir.filePath("nonexistent.json"))->histogramHeight(), 120);

        // copy() is deep
        auto c = b->copy();
        c->defaultDocumentSettings()->defaultSessionSettings()->setCircleTimeRadius(1.0);
        QCOMPARE(b->defaultDocumentSettings()->defaultSessionSettings()->circleTimeRadius(), 45.0);
    }

    void momentaneousInfoMerge() {
        ApplicationSettings a;
        a.setMomentaneousInfoPropertyTypes({{"Pace", false}, {"Speed", true}});
        auto& m = a.momentaneousInfoPropertyTypes();
        QCOMPARE(m.size(), ApplicationSettings::availableMomentaneousInfoPropertyTypes().size());
        QCOMPARE(m[0].routePropertyType, QString("Pace"));
        QCOMPARE(m[0].selected, false);
        a.setLapPropertyTypes({{"Pace", false}, {"Pace", true}, {"Speed", true}});
        QCOMPARE(a.lapPropertyTypes().size(), size_t(2));
    }

    void scaleCreators() {
        TimeScaleCreator t(0.0, 3600.0, 10, true);
        QCOMPARE(t.markerInterval(), 900.0);
        QCOMPARE(t.scaleStartValue(), 0.0);
        QCOMPARE(t.scaleEndValue(), 3600.0);
        QCOMPARE(t.noOfMarkers(), 5);
        QCOMPARE(t.markerValue(2), 1800.0);

        TimeScaleCreator t2(10.0, 100.0, 5, false);  // raw 22.5 -> 30
        QCOMPARE(t2.markerInterval(), 30.0);
        QCOMPARE(t2.firstMarkerValue(), 30.0);
        QCOMPARE(t2.lastMarkerValue(), 90.0);
        QCOMPARE(t2.noOfMarkers(), 3);

        DoubleScaleCreator d(0.0, 97.0, 10, true);
        QCOMPARE(d.markerInterval(), 20.0);
        QCOMPARE(d.scaleEndValue(), 100.0);
        QCOMPARE(d.noOfMarkers(), 6);

        DoubleScaleCreator d2(3.0, 97.0, 10, false);
        QCOMPARE(d2.firstMarkerValue(), 20.0);
        QCOMPARE(d2.lastMarkerValue(), 80.0);
        QCOMPARE(d2.noOfMarkers(), 4);
        QCOMPARE(d2.scaleStartValue(), 3.0);

        // Zero range: like the original, this degenerates (double.Epsilon / 9 underflows to 0 -> NaN interval);
        // just make sure it does not crash.
        DoubleScaleCreator d3(5.0, 5.0, 10, true);
        Q_UNUSED(d3.noOfMarkers());

        IntScaleCreator i(0, 95, 10, true);
        QCOMPARE(i.markerInterval(), 20.0);
        QCOMPARE(i.scaleEndValue(), 100.0);
    }

    void converters() {
        TimeConverter et(TimeConverter::TimeConverterType::ElapsedTime);
        QCOMPARE(et.toString(125.7), QString("2:05"));
        QCOMPARE(et.toString(3725.0), QString("1:02:05"));
        QCOMPARE(et.toString(std::optional<double>()), QString());
        QCOMPARE(et.toNumeric("2:05"), std::optional<double>(125.0));
        QCOMPARE(et.toNumeric("1:02:05"), std::optional<double>(3725.0));
        QCOMPARE(et.toNumeric("3"), std::optional<double>(180.0));
        QVERIFY(!et.toNumeric("x:1"));
        QCOMPARE(et.toString(TimeSpan(0, 5, 3)), QString("5:03"));

        TimeConverter tod(TimeConverter::TimeConverterType::TimeOfDay);
        QCOMPARE(tod.toNumeric("1:30"), std::optional<double>(5400.0));
        QCOMPARE(tod.toString(5400.0 + 86400.0), QString("1:30:00"));

        IntConverter ic;
        QCOMPARE(ic.toNumeric("1 234"), std::optional<double>(1234.0));
        QVERIFY(!ic.toNumeric("1.5"));
    }

    void markerDrawers() {
        SessionSettings s;
        for (const auto& [type, drawer] : s.markerDrawers()) {
            QImage img = newImage(64, 64);
            {
                QPainter p(&img);
                drawer->draw(p, PointD(32.0, 32.0), 1.0);
            }
            const int centreAlpha = qAlpha(img.pixel(32, 32));
            const int ringAlpha = qAlpha(img.pixel(32 + 10, 32));
            const int outsideAlpha = qAlpha(img.pixel(32 + 15, 32));
            QCOMPARE(outsideAlpha, 0);
            if (std::dynamic_pointer_cast<CircleDrawer>(drawer)) {
                QCOMPARE(centreAlpha, 0);  // ring only
                QVERIFY(ringAlpha > 0);    // radius 12, width 3 -> ring 9..12
            } else if (std::dynamic_pointer_cast<DiscDrawer>(drawer)) {
                QVERIFY(centreAlpha > 0);
                QCOMPARE(ringAlpha, 0);  // radius 6
            } else {
                QVERIFY(centreAlpha > 0);
            }
        }
        // zoom scales the marker
        CircleDrawer c(QColor(255, 0, 0), 12.0, 3.0);
        QImage img = newImage(64, 64);
        {
            QPainter p(&img);
            c.draw(p, PointD(32.0, 32.0), 2.0);  // ring 18..24
        }
        QCOMPARE(qAlpha(img.pixel(32 + 10, 32)), 0);
        QVERIFY(qAlpha(img.pixel(32 + 21, 32)) > 0);
        // JSON round trip of a drawer
        auto j = IMarkerDrawer::fromJson(c.toJson());
        QVERIFY(std::dynamic_pointer_cast<CircleDrawer>(j));
        QCOMPARE(std::dynamic_pointer_cast<CircleDrawer>(j)->lineWidth(), 3.0);
    }

    void imageEncoders() {
        QImage img(16, 16, QImage::Format_RGB32);
        img.fill(Qt::red);
        const std::vector<std::shared_ptr<IImageEncodingInfo>> encoders = {std::make_shared<JpegEncodingInfo>(0.8),
                                                                           std::make_shared<PngEncodingInfo>(),
                                                                           std::make_shared<TiffEncodingInfo>()};
        for (const auto& e : encoders) {
            QBuffer buf;
            buf.open(QIODevice::WriteOnly);
            QVERIFY2(e->save(img, &buf), e->encoder().constData());
            QVERIFY(buf.size() > 0);
        }
    }

    void commonUtil() {
        QCOMPARE(CommonUtil::createValidFileName(" a<b>:c?.txt "), QString("abc.txt"));
        QCOMPARE(CommonUtil::getDownloadedFileName("C:/x.gpx"), QString("C:/x.gpx"));
    }
};

QTEST_MAIN(SettingsTests)
#include "test_settings.moc"
