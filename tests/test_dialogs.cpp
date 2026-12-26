// Smoke tests for the standalone dialogs and controls (fr::ui). The document/export related dialogs are covered by
// test_ui_documents.cpp and test_ui_export.cpp. Every widget is grabbed into <temp>/fastroute_dialog_grabs.
#include "core/ApplicationSettings.h"
#include "core/ColorRange.h"
#include "core/Foundation.h"
#include "core/Gradient.h"
#include "core/numeric/DoubleScaleCreator.h"
#include "core/numeric/NumericConverter.h"
#include "ui/dialogs/AboutBox.h"
#include "ui/dialogs/ApplicationSettingsEditor.h"
#include "ui/dialogs/ColorChooser.h"
#include "ui/dialogs/ColorRangeIntervalEditor.h"
#include "ui/dialogs/ExceptionMessageBox.h"
#include "ui/dialogs/GradientEditor.h"
#include "ui/dialogs/SelectUICultureForm.h"
#include "ui/dialogs/TimeDialog.h"
#include "ui/dialogs/UrlDialog.h"
#include "ui/widgets/ColorHandler.h"
#include "ui/widgets/ColorRangeIntervalSlider.h"
#include "ui/widgets/GradientComboBox.h"
#include "ui/widgets/GradientListBox.h"
#include "ui/widgets/ScrollableLabel.h"

#include <QCoreApplication>
#include <QDir>
#include <QLabel>
#include <QSignalSpy>
#include <QTest>
#include <QToolBar>

using namespace fr;
using namespace fr::ui;

class TestDialogs : public QObject {
    Q_OBJECT

    QString grabDir_;

    void grab(QWidget* w, const QString& name) {
        w->adjustSize();
        const QPixmap pixmap = w->grab();
        QVERIFY(!pixmap.isNull());
        QVERIFY(pixmap.save(grabDir_ + QLatin1Char('/') + name + QStringLiteral(".png")));
    }

private slots:
    void initTestCase() {
        QCoreApplication::setApplicationVersion(QStringLiteral("1.2.3"));
        grabDir_ = QDir::temp().filePath(QStringLiteral("fastroute_dialog_grabs"));
        QDir().mkpath(grabDir_);
    }

    void colorHandler() {
        const auto ahsv = ColorHandler::ARGBtoAHSV(ColorHandler::ARGB(255, 255, 0, 0));
        QCOMPARE(ahsv.hue, 0);
        QCOMPARE(ahsv.saturation, 255);
        QCOMPARE(ahsv.value, 255);
        const auto argb = ColorHandler::AHSVtoARGB(ColorHandler::AHSV(128, 85, 255, 255));  // 120 degrees = green
        QCOMPARE(argb.alpha, 128);
        QCOMPARE(argb.green, 255);
        QVERIFY(argb.red < 5);
    }

    void colorChooser() {
        ColorChooser dialog;
        dialog.setColor(QColor(10, 200, 30, 180));
        const QColor c = dialog.color();
        QVERIFY(std::abs(c.red() - 10) <= 2 && std::abs(c.green() - 200) <= 2 && std::abs(c.blue() - 30) <= 2);
        QCOMPARE(c.alpha(), 180);
        grab(&dialog, QStringLiteral("ColorChooser"));
        QCOMPARE(dialog.color().alpha(), 180);  // painting keeps the color
    }

    void timeDialog() {
        TimeDialog dialog;
        const DateTime initial = DateTime(2024, 5, 17, 10, 0, 0, 0, DateTimeKind::Utc);
        dialog.setInitialTime(initial);
        QCOMPARE(dialog.time(), initial);
        grab(&dialog, QStringLiteral("TimeDialog"));
    }

    void urlDialog() {
        UrlDialog dialog;
        dialog.setUrls({QStringLiteral("www.example.com/map.jpg"), QStringLiteral("ftp://x/y.gpx")});
        const auto urls = dialog.urls();
        QCOMPARE(urls.size(), size_t(2));
        QCOMPARE(urls[0], QStringLiteral("http://www.example.com/map.jpg"));
        QCOMPARE(urls[1], QStringLiteral("ftp://x/y.gpx"));
        grab(&dialog, QStringLiteral("UrlDialog"));
    }

    void aboutBox() {
        AboutBox dialog;
        QCOMPARE(AboutBox::formattedVersion(), QStringLiteral("1.2.3"));
        QVERIFY(dialog.findChild<QLabel*>("author")->text().contains("https://github.com/Vikvoch\""));
        QVERIFY(dialog.findChild<QLabel*>("repository")->text().contains("https://github.com/Vikvoch/FastRoute\""));
        grab(&dialog, QStringLiteral("AboutBox"));
    }

    void selectUICultureForm() {
        SelectUICultureForm dialog;
        QCOMPARE(SelectUICultureForm::availableCultures().size(), 10);
        dialog.setUiCulture(QStringLiteral("sv-SE"));
        QCOMPARE(dialog.uiCulture(), QStringLiteral("sv"));
        dialog.setUiCulture(QStringLiteral("nb-NO"));
        QCOMPARE(dialog.uiCulture(), QStringLiteral("no"));
        dialog.setUiCulture(QStringLiteral("xx"));
        QCOMPARE(dialog.uiCulture(), QStringLiteral("en"));
        grab(&dialog, QStringLiteral("SelectUICultureForm"));
    }

    void exceptionMessageBox() {
        ExceptionMessageBox dialog(QStringLiteral("Error"), fr::Exception(QStringLiteral("Something failed")));
        QCOMPARE(dialog.message(), QStringLiteral("Something failed"));
        QVERIFY(!dialog.stackTraceVisible());
        dialog.setStackTraceVisible(true);
        QVERIFY(dialog.stackTraceVisible());
        QVERIFY(dialog.details().startsWith(QStringLiteral("Something failed")));
        grab(&dialog, QStringLiteral("ExceptionMessageBox"));
    }

    void gradientEditor() {
        auto g1 = std::make_shared<Gradient>(Qt::red, Qt::blue);
        g1->setName(QStringLiteral("Red-blue"));
        auto g2 = std::make_shared<Gradient>(Gradient::ColorStops{{Qt::green, 0.0}, {Qt::yellow, 0.5}, {Qt::black, 1.0}});
        g2->setName(QStringLiteral("Green"));
        GradientEditor dialog;
        dialog.setGradients({g1, g2});
        dialog.setCurrentGradient(g2->copy());
        QCOMPARE(dialog.currentGradient(), g2);
        QCOMPARE(dialog.gradients().size(), size_t(2));
        dialog.resize(533, 333);
        grab(&dialog, QStringLiteral("GradientEditor"));
        dialog.setCurrentGradient(nullptr);
        QVERIFY(!dialog.currentGradient());
    }

    void gradientListAndCombo() {
        GradientListBox list;
        list.setGradients({std::make_shared<Gradient>(Qt::white, Qt::red)});
        QVERIFY(list.selectedGradient());
        list.resize(182, 100);
        grab(&list, QStringLiteral("GradientListBox"));
        GradientComboBox combo;
        combo.addGradientItem(std::make_shared<GradientListItem>(std::make_shared<Gradient>(Qt::yellow, Qt::blue), QString()));
        QVERIFY(combo.selectedGradientItem());
        grab(&combo, QStringLiteral("GradientComboBox"));
    }

    void colorRangeIntervalSlider() {
        ToolstripColorRangeIntervalSlider action;
        ColorRangeIntervalSlider* slider = action.sliderControl();
        QVERIFY(slider);
        auto range = std::make_shared<ColorRange>(std::make_shared<Gradient>(Qt::green, Qt::red), 2.0, 8.0);
        slider->setMinValue(0.0);
        slider->setMaxValue(10.0);
        slider->setColorRange(range);
        slider->setScaleCreator(std::make_shared<numeric::DoubleScaleCreator>(0.0, 10.0, 11, false));
        slider->setNumericConverter(std::make_shared<numeric::NumericConverter>());
        slider->setAlphaAdjustment(3.0);
        QCOMPARE(slider->alphaAdjustment(), 1.0);
        QSignalSpy spy(&action, &ToolstripColorRangeIntervalSlider::colorRangeStartValueChanged);
        range->setStartValue(3.0);
        QCOMPARE(spy.count(), 1);
        QToolBar toolbar;
        toolbar.addAction(&action);
        grab(slider, QStringLiteral("ColorRangeIntervalSlider"));
        slider->setColorRange(nullptr);  // must not crash
        grab(slider, QStringLiteral("ColorRangeIntervalSliderEmpty"));
    }

    void colorRangeIntervalEditor() {
        ColorRangeIntervalEditor dialog(std::make_shared<numeric::NumericConverter>(), 1.5, 4.0);
        QCOMPARE(dialog.intervalStart(), 1.5);
        QCOMPARE(dialog.intervalEnd(), 4.0);
        dialog.setIntervalStart(10.0);
        QCOMPARE(dialog.intervalStart(), 4.0);  // clamped to the end
        grab(&dialog, QStringLiteral("ColorRangeIntervalEditor"));
    }

    void scrollableLabel() {
        ScrollableLabel label;
        label.resize(300, 30);
        label.setText(QStringLiteral("Short"));
        QVERIFY(!label.scrollbarVisible());
        label.setText(QString(QStringLiteral("A long dynamic help text that wraps. ")).repeated(20));
        QVERIFY(label.scrollbarVisible());
        QVERIFY(label.height() <= label.maxHeight());
        grab(&label, QStringLiteral("ScrollableLabel"));
    }

    void applicationSettingsEditor() {
        auto settings = std::make_shared<ApplicationSettings>();
        ApplicationSettingsEditor dialog;
        dialog.setApplicationSettings(settings);
        QCOMPARE(dialog.applicationSettings(), settings);
        grab(&dialog, QStringLiteral("ApplicationSettingsEditor"));
    }
};

QTEST_MAIN(TestDialogs)
#include "test_dialogs.moc"
