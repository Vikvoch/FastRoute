// Tests for fr::ui::Canvas (map + route view, mouse tools) and fr::ui::MainWindow (layout smoke test).
#include <QDir>
#include <QMouseEvent>
#include <QPainter>
#include <QTableView>
#include <QStandardPaths>
#include <QtTest>

#include "core/AdjustedRoute.h"
#include "core/ApplicationSettings.h"
#include "core/Document.h"
#include "core/DocumentSettings.h"
#include "core/Handle.h"
#include "core/Lap.h"
#include "core/LapCollection.h"
#include "core/LapType.h"
#include "core/Map.h"
#include "core/Route.h"
#include "core/Session.h"
#include "core/SessionCollection.h"
#include "core/actions/IAction.h"
#include "core/importers/GPXImporter.h"
#include "core/importers/ImportResult.h"
#include "ui/MainWindow.h"
#include "ui/ResxTranslator.h"
#include "ui/widgets/Canvas.h"

using namespace fr;
using namespace fr::ui;

namespace {
QString testFile(const QString& name) { return QDir(QString::fromUtf8(FR_TESTDATA_DIR)).filePath(name); }

QString outDir() {
    const QString dir = QDir::temp().filePath("fastroute_test_ui_canvas");
    QDir().mkpath(dir);
    return dir;
}

void sendMouse(QWidget* w, QEvent::Type type, const QPoint& pos, Qt::MouseButton button, Qt::MouseButtons buttons,
               Qt::KeyboardModifiers mods = Qt::NoModifier) {
    QMouseEvent e(type, QPointF(pos), w->mapToGlobal(QPointF(pos)), button, buttons, mods);
    QApplication::sendEvent(w, &e);
}
}  // namespace

class UiCanvasTests : public QObject {
    Q_OBJECT
private slots:
    void initTestCase();
    void canvasRenderingAndTools();
    void translator();
    void mainWindowScreenshot();

private:
    DocumentPtr createDocument();
};

void UiCanvasTests::initTestCase() {
    QCoreApplication::setApplicationName("FastRouteTest");
    QStandardPaths::setTestModeEnabled(true);
}

DocumentPtr UiCanvasTests::createDocument() {
    const QString path = testFile(QStringLiteral("choceň.gpx"));
    if (!QFile::exists(path)) return nullptr;
    importers::GPXImporter importer;
    importer.setFileName(path);
    importer.import();
    if (!importer.importResult()->succeeded()) return nullptr;
    RoutePtr route = importer.importResult()->route();
    const DateTime t0 = route->firstWaypoint()->time();
    const DateTime t1 = route->lastWaypoint()->time();
    auto laps = std::make_shared<LapCollection>();
    laps->add(std::make_shared<Lap>(t0, LapType::Start));
    laps->add(std::make_shared<Lap>(t0 + TimeSpan((t1 - t0).ticks() / 2), LapType::Lap));
    laps->add(std::make_shared<Lap>(t1, LapType::Stop));
    QImage blank(1600, 1400, QImage::Format_ARGB32);
    blank.fill(QColor(250, 250, 240));
    {
        QPainter p(&blank);
        p.setPen(QColor(200, 200, 255));
        for (int x = 0; x < blank.width(); x += 100) p.drawLine(x, 0, x, blank.height());
        for (int y = 0; y < blank.height(); y += 100) p.drawLine(0, y, blank.width(), y);
    }
    auto doc = std::make_shared<Document>(std::make_shared<Map>(blank), route, laps, std::make_shared<DocumentSettings>());
    doc->initialize();
    return doc;
}

void UiCanvasTests::canvasRenderingAndTools() {
    DocumentPtr doc = createDocument();
    if (!doc) QSKIP("no GPX test data");
    Canvas canvas;
    canvas.resize(900, 700);
    canvas.show();
    QVERIFY(QTest::qWaitForWindowExposed(&canvas));

    int actions = 0;
    QString lastActionType;
    connect(&canvas, &Canvas::actionPerformed, this, [&](actions::IActionPtr a) {
        actions++;
        lastActionType = typeid(*a).name();
    });
    int hovers = 0;
    connect(&canvas, &Canvas::routeMouseHover, this, [&](ParameterizedLocation, bool) { hovers++; });

    canvas.setPreventRedraw(true);
    canvas.setDocument(doc);
    canvas.setCurrentSession((*doc->sessions())[0]);
    SessionCollection selected;
    selected.add(canvas.currentSession());
    canvas.setSelectedSessions(selected);
    canvas.setPreventRedraw(false);
    canvas.init();
    canvas.setCurrentMouseTool(Canvas::MouseTool::Pointer);
    QApplication::processEvents();
    QVERIFY(canvas.grab().save(QDir(outDir()).filePath("canvas_extended.png")));

    // Zoom
    canvas.setZoom(0.5);
    QCOMPARE(canvas.zoom(), 0.5);
    QApplication::processEvents();
    QVERIFY(canvas.grab().save(QDir(outDir()).filePath("canvas_zoom50.png")));
    canvas.setZoom(5.0);
    QCOMPARE(canvas.zoom(), 2.0);  // clamped to MaxZoom
    canvas.setZoom(1.0);

    // Adjust route: add a handle by dragging a point of the route.
    canvas.setCurrentMouseTool(Canvas::MouseTool::AdjustRoute);
    const SessionPtr session = canvas.currentSession();
    const int handlesBefore = static_cast<int>(session->handles().size());
    auto seg = session->adjustedRoute()->segments().front();
    const PointD routePoint = seg->waypoints()[seg->waypoints().size() / 3]->location();
    canvas.centerMap(routePoint);
    QApplication::processEvents();
    QWidget* panel = canvas.canvasPanel();
    const QPoint p0 = canvas.mapToPanel(routePoint);
    QVERIFY(panel->rect().contains(p0));
    sendMouse(panel, QEvent::MouseMove, p0, Qt::NoButton, Qt::NoButton);
    QVERIFY(hovers > 0);
    sendMouse(panel, QEvent::MouseButtonPress, p0, Qt::LeftButton, Qt::LeftButton);
    const QPoint p1 = p0 + QPoint(60, 40);
    sendMouse(panel, QEvent::MouseMove, p0 + QPoint(30, 20), Qt::NoButton, Qt::LeftButton);
    sendMouse(panel, QEvent::MouseMove, p1, Qt::NoButton, Qt::LeftButton);
    sendMouse(panel, QEvent::MouseButtonRelease, p1, Qt::LeftButton, Qt::NoButton);
    QCOMPARE(actions, 1);
    QVERIFY(lastActionType.contains("AddHandleAction"));
    QCOMPARE(static_cast<int>(session->handles().size()), handlesBefore + 1);

    // Move the new handle again (hover over it, drag).
    sendMouse(panel, QEvent::MouseMove, p1 + QPoint(1, 1), Qt::NoButton, Qt::NoButton);
    sendMouse(panel, QEvent::MouseMove, p1, Qt::NoButton, Qt::NoButton);
    sendMouse(panel, QEvent::MouseButtonPress, p1, Qt::LeftButton, Qt::LeftButton);
    const QPoint p2 = p1 + QPoint(-20, 30);
    sendMouse(panel, QEvent::MouseMove, p2, Qt::NoButton, Qt::LeftButton);
    sendMouse(panel, QEvent::MouseButtonRelease, p2, Qt::LeftButton, Qt::NoButton);
    QCOMPARE(actions, 2);
    QVERIFY(lastActionType.contains("MoveHandleAction"));
    QCOMPARE(static_cast<int>(session->handles().size()), handlesBefore + 1);
    sendMouse(panel, QEvent::MouseMove, p2 + QPoint(1, 0), Qt::NoButton, Qt::NoButton);
    QApplication::processEvents();
    QVERIFY(canvas.grab().save(QDir(outDir()).filePath("canvas_adjust.png")));

    // Ctrl+click on the handle deletes it.
    sendMouse(panel, QEvent::MouseMove, p2, Qt::NoButton, Qt::NoButton);
    sendMouse(panel, QEvent::MouseButtonPress, p2, Qt::LeftButton, Qt::LeftButton, Qt::ControlModifier);
    sendMouse(panel, QEvent::MouseButtonRelease, p2, Qt::LeftButton, Qt::NoButton, Qt::ControlModifier);
    QCOMPARE(actions, 3);
    QVERIFY(lastActionType.contains("DeleteHandleAction"));
    QCOMPARE(static_cast<int>(session->handles().size()), handlesBefore);

    // Zoom in tool (click without rubber band: x 4/3), zoom out tool (x 0.75).
    canvas.setCurrentMouseTool(Canvas::MouseTool::ZoomIn);
    const QPoint c = panel->rect().center();
    sendMouse(panel, QEvent::MouseButtonPress, c, Qt::LeftButton, Qt::LeftButton);
    sendMouse(panel, QEvent::MouseButtonRelease, c, Qt::LeftButton, Qt::NoButton);
    QVERIFY(std::abs(canvas.zoom() - 4.0 / 3.0) < 1e-9);
    canvas.setCurrentMouseTool(Canvas::MouseTool::ZoomOut);
    sendMouse(panel, QEvent::MouseButtonPress, c, Qt::LeftButton, Qt::LeftButton);
    sendMouse(panel, QEvent::MouseButtonRelease, c, Qt::LeftButton, Qt::NoButton);
    QVERIFY(std::abs(canvas.zoom() - 1.0) < 1e-9);

    // Panning with the pointer tool.
    canvas.setCurrentMouseTool(Canvas::MouseTool::Pointer);
    canvas.centerMap(PointD(800, 700));
    const QPoint before = canvas.mapToPanel(PointD(800, 700));
    sendMouse(panel, QEvent::MouseButtonPress, QPoint(10, 10), Qt::LeftButton, Qt::LeftButton);
    sendMouse(panel, QEvent::MouseMove, QPoint(60, 40), Qt::NoButton, Qt::LeftButton);
    sendMouse(panel, QEvent::MouseButtonRelease, QPoint(60, 40), Qt::LeftButton, Qt::NoButton);
    QCOMPARE(canvas.mapToPanel(PointD(800, 700)), before + QPoint(50, 30));

    // Lap tool: hover a route point away from existing laps and click -> AddLapAction.
    canvas.setCurrentMouseTool(Canvas::MouseTool::Lap);
    seg = session->adjustedRoute()->segments().front();  // recreated by the actions
    const PointD lapPoint = seg->waypoints()[seg->waypoints().size() / 5]->location();
    canvas.centerMap(lapPoint);
    const QPoint lp = canvas.mapToPanel(lapPoint);
    const int lapsBefore = session->laps()->count();
    sendMouse(panel, QEvent::MouseMove, lp, Qt::NoButton, Qt::NoButton);
    sendMouse(panel, QEvent::MouseButtonPress, lp, Qt::LeftButton, Qt::LeftButton);
    sendMouse(panel, QEvent::MouseButtonRelease, lp, Qt::LeftButton, Qt::NoButton);
    QCOMPARE(session->laps()->count(), lapsBefore + 1);
    QApplication::processEvents();
    QVERIFY(canvas.grab().save(QDir(outDir()).filePath("canvas_lap.png")));
    qInfo() << "Canvas screenshots in" << outDir();
}

void UiCanvasTests::translator() {
    ResxTranslator t;
    QVERIFY(t.loadLanguage("sv-SE"));
    QVERIFY(!t.translate("Whatever", "&File").isEmpty());
    QVERIFY(t.translate("Other", "&File") == t.translate("Main", "&File"));
    QVERIFY(!t.loadLanguage("en"));
    QCOMPARE(ResxTranslator::languageForCulture("nb-NO"), QString("no"));
}

void UiCanvasTests::mainWindowScreenshot() {
    auto settings = std::make_shared<ApplicationSettings>();
    auto* w = new MainWindow(settings);
    w->resize(1280, 800);
    w->show();
    QVERIFY(QTest::qWaitForWindowExposed(w));
    QApplication::processEvents();
    QVERIFY(w->grab().save(QDir(outDir()).filePath("main_empty.png")));
    const QString qrt = testFile(QStringLiteral("choceň_ko-p3-2.qrt"));
    if (QFile::exists(qrt)) {
        QVERIFY(w->openDocumentWithFileName(qrt, false));
        QApplication::processEvents();
        QTest::qWait(100);
        QVERIFY(w->canvas()->document() != nullptr);
        QVERIFY(w->lapGrid()->model()->rowCount() > 0);
        QVERIFY(w->grab().save(QDir(outDir()).filePath("main_document.png")));
    }
    {
        const QString k = testFile(QStringLiteral("kamensky_h16c.qrt"));
        if (QFile::exists(k)) {
            QVERIFY(w->openDocumentWithFileName(k, false));
            QApplication::processEvents();
            QVERIFY(w->grab().save(QDir(outDir()).filePath("main_kamensky.png")));
        }
    }
    w->setDocumentChangedForTest(false);
    delete w;  // (no close(): closeEvent would save the settings)
}

QTEST_MAIN(UiCanvasTests)
#include "test_ui_canvas.moc"
