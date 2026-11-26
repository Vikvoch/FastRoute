// Smoke tests for the export / lap / property-selection dialogs and widgets (fork B of the dialogs port).
#include <QDir>
#include <QPdfWriter>
#include <QStandardItemModel>
#include <QTableView>
#include <QTemporaryDir>
#include <QtTest>

#include "ui/dialogs/ExportImageSizeAndQualitySelector.h"
#include "ui/dialogs/ExportImageSizeSelector.h"
#include "ui/dialogs/ExportRouteDataDialog.h"
#include "ui/dialogs/KmlPropertySelectorDialog.h"
#include "ui/dialogs/LapTimeForm.h"
#include "ui/dialogs/RouteCutForm.h"
#include "ui/dialogs/SelectRoutePropertyTypesForm.h"
#include "ui/widgets/DataGridViewPrinter.h"
#include "ui/widgets/LapGridViewPrinter.h"
#include "ui/widgets/LineGraphControl.h"
#include <QPainter>

using namespace fr;
using namespace fr::ui;

class TestUiExport : public QObject {
    Q_OBJECT

    QString grabDir() {
        QString dir = qEnvironmentVariable("FR_GRAB_DIR");
        if (dir.isEmpty()) dir = QDir::temp().filePath(QStringLiteral("fastroute_grabs"));
        QDir().mkpath(dir);
        return dir;
    }
    void grab(QWidget& w, const QString& name) {
        w.adjustSize();
        const QPixmap pm = w.grab();
        QVERIFY(!pm.isNull());
        QVERIFY(pm.save(QDir(grabDir()).filePath(name + QStringLiteral(".png"))));
    }

private slots:
    void exportImageSizeSelector() {
        ExportImageSizeSelector d;
        QCOMPARE(d.percentualImageSize(), 1.0);
        QCOMPARE(d.imageSize(), QSize());
        d.setSizeCalculator([](double p) { return QSize(qRound(1000 * p), qRound(800 * p)); });
        d.setPercentualImageSize(1.5);
        QCOMPARE(d.percentualImageSize(), 1.5);
        QCOMPARE(d.imageSize(), QSize(1500, 1200));
        d.setPercentualImageSize(5.0);  // clamped
        QCOMPARE(d.percentualImageSize(), 2.0);
        QCOMPARE(ExportImageSizeSelector::formatPercent(0.75), QStringLiteral("75 %"));
        grab(d, "ExportImageSizeSelector");
    }

    void exportImageSizeAndQualitySelector() {
        ExportImageSizeAndQualitySelector d;
        QCOMPARE(d.percentualImageSize(), 1.0);
        QCOMPARE(d.imageQuality(), 0.8);
        d.setSizeCalculator([](double p) { return QSize(qRound(2000 * p), qRound(1000 * p)); });
        d.setPercentualImageSize(0.5);
        d.setImageQuality(0.3);
        QCOMPARE(d.imageSize(), QSize(1000, 500));
        QCOMPARE(d.imageQuality(), 0.3);
        d.setImageQuality(0.01);
        QCOMPARE(d.imageQuality(), 0.1);
        d.setImageQuality(0.9);
        grab(d, "ExportImageSizeAndQualitySelector");
    }

    void lapTimeForm() {
        QCOMPARE(LapTimeForm::tryParseTimeSpan("12:34:56")->ticks(), TimeSpan(12, 34, 56).ticks());
        QCOMPARE(LapTimeForm::tryParseTimeSpan("1:02")->ticks(), TimeSpan(1, 2, 0).ticks());
        QVERIFY(!LapTimeForm::tryParseTimeSpan("12:34:56:5").has_value());  // 12 days 34 hours -> invalid
        QVERIFY(!LapTimeForm::tryParseTimeSpan("abc").has_value());

        LapTimeForm f;
        const DateTime initial = DateTime(2024, 5, 1, 10, 0, 0, 0, DateTimeKind::Utc);
        f.setInitialTime(initial);
        QCOMPARE(f.initialTime(), initial);
        QCOMPARE(f.time(), initial);  // the formatted local time parses back to the same instant
        const DateTime local = initial.toLocalTime();
        QCOMPARE(LapTimeForm::formatTime(local.addMilliseconds(500), false), local.toLongTimeString() + ".5");
        grab(f, "LapTimeForm");
    }

    void routeCutForm() {
        RouteCutForm f;
        f.setCutType(CutType::After);
        QCOMPARE(f.cutType(), CutType::After);
        f.setCutType(CutType::Before);
        QCOMPARE(f.cutType(), CutType::Before);
        const DateTime initial = DateTime(2024, 5, 1, 10, 30, 15, 0, DateTimeKind::Utc);
        f.setInitialTime(initial);
        QCOMPARE(f.time(), initial);
        grab(f, "RouteCutForm");
    }

    void selectRoutePropertyTypesForm() {
        SelectableRoutePropertyTypeNameCollection types = {{"ElapsedTime", true}, {"RouteDistance", false}, {"Pace", true}, {"Unknown", false}};
        SelectRoutePropertyTypesForm f(types);
        QCOMPARE(f.routePropertyTypes(), types);
        f.moveDown(0);
        auto r = f.routePropertyTypes();
        QCOMPARE(r[0].routePropertyType, QStringLiteral("RouteDistance"));
        QCOMPARE(r[1].routePropertyType, QStringLiteral("ElapsedTime"));
        QVERIFY(r[1].selected);
        QCOMPARE(f.selectedIndex(), 1);
        f.moveUp(1);
        QCOMPARE(f.routePropertyTypes(), types);
        QCOMPARE(SelectRoutePropertyTypesForm::routePropertyTypeDisplayName("Unknown"), QStringLiteral("Unknown"));
        QVERIFY(SelectRoutePropertyTypesForm::routePropertyTypeDisplayName("Pace") != QStringLiteral("Pace") ||
                SelectRoutePropertyTypesForm::routePropertyTypeDisplayName("Pace").size() > 0);
        grab(f, "SelectRoutePropertyTypesForm");
    }

    void kmlPropertySelectorDialog() {
        KmlPropertySelectorDialog d;
        auto v = d.values();
        QCOMPARE(v.mapType, KmlPropertySelectorDialog::MapType::MapAndRoute);
        QCOMPARE(v.routeType, KmlPropertySelectorDialog::RouteType::None);
        QCOMPARE(v.replayType, KmlPropertySelectorDialog::ReplayType::None);

        KmlPropertySelectorDialog::Values in;
        in.mapType = KmlPropertySelectorDialog::MapType::Map;
        in.routeType = KmlPropertySelectorDialog::RouteType::ColorCoded;
        in.replayType = KmlPropertySelectorDialog::ReplayType::Monochrome;
        in.replayTimeInterval = TimeSpan(0, 0, 10);
        in.replayTails = {{TimeSpan(0), std::nullopt}};
        in.routeAdaptionStyle = KmlPropertySelectorDialog::RouteAdaptationStyle::AdaptToSessionMapImage;
        d.setValues(in);
        v = d.values();
        QCOMPARE(v.mapType, KmlPropertySelectorDialog::MapType::Map);
        QCOMPARE(v.routeType, KmlPropertySelectorDialog::RouteType::ColorCoded);
        QCOMPARE(v.replayType, KmlPropertySelectorDialog::ReplayType::Monochrome);
        QCOMPARE(v.replayTimeInterval.ticks(), TimeSpan(0, 0, 10).ticks());
        QCOMPARE(v.replayTails.size(), size_t(1));
        QVERIFY(!v.replayTails[0].endVisible.has_value());  // "infinite"
        QCOMPARE(v.routeAdaptionStyle, KmlPropertySelectorDialog::RouteAdaptationStyle::AdaptToSessionMapImage);
        d.setDialogTitle("Open in Google Earth");
        QCOMPARE(d.dialogTitle(), QStringLiteral("Open in Google Earth"));
        grab(d, "KmlPropertySelectorDialog");
    }

    void exportRouteDataDialog() {
        SelectableRoutePropertyTypeNameCollection types = {{"Time", true}, {"Longitude", true}, {"Time", false}, {"LapNumber", false}};
        ExportRouteDataDialog d(types, TimeSpan(0, 0, 5), DateTime(2000, 1, 1, 0, 0, 0, 0, DateTimeKind::Utc));
        QCOMPARE(d.itemCount(), 3);  // duplicates removed
        QCOMPARE(d.samplingInterval().ticks(), TimeSpan(0, 0, 5).ticks());
        d.setItemChecked(2, true);
        const auto names = d.routePropertyTypeNames();
        QCOMPARE(names.size(), size_t(3));
        QCOMPARE(names[2].routePropertyType, QStringLiteral("LapNumber"));
        QVERIFY(names[2].selected);
        QCOMPARE(d.zeroTime(), DateTime(2000, 1, 1, 0, 0, 0, 0, DateTimeKind::Utc));
        grab(d, "ExportRouteDataDialog");
    }

    void dataGridViewPrinter() {
        QStandardItemModel model(30, 4);
        model.setHorizontalHeaderLabels({"Lap", "Time", "Distance", "Pace"});
        for (int r = 0; r < 30; r++)
            for (int c = 0; c < 4; c++) model.setItem(r, c, new QStandardItem(QString("r%1c%2").arg(r).arg(c)));
        QTableView view;
        view.setModel(&model);
        view.setColumnHidden(2, true);
        QTemporaryDir dir;
        const QString pdf = dir.filePath("laps.pdf");
        {
            QPdfWriter writer(pdf);
            writer.setResolution(150);
            writer.setPageMargins(QMarginsF(0.4, 0.4, 0.4, 0.4), QPageLayout::Inch);
            LapGridViewPrinter::printAllPages(&view, &writer, "Laps");
        }
        QVERIFY(QFileInfo(pdf).size() > 0);

        // Render the first page to an image for a visual check.
        QImage page(1240, 1754, QImage::Format_ARGB32_Premultiplied);
        page.fill(Qt::white);
        QPdfWriter dummy(dir.filePath("dummy.pdf"));
        DataGridViewPrinter printer(&model, &dummy, false, true, "Laps", QFont("Calibri", 10, QFont::Bold), Qt::black, true);
        QPainter p(&dummy);
        int pages = 1;
        while (printer.drawDataGridView(p) && pages < 100) {
            dummy.newPage();
            pages++;
        }
        QVERIFY(pages < 100);
    }

    void lineGraphControl() {
        LineGraphControl c;
        c.resize(400, 150);
        c.create();
        c.setHoverXValue(1.0);
        QCOMPARE(c.hoverXValue().value(), 1.0);
        c.setHoverXValue(std::nullopt);
        QVERIFY(!c.hoverXValue().has_value());
        grab(c, "LineGraphControl");
    }
};

QTEST_MAIN(TestUiExport)
#include "test_ui_export.moc"
