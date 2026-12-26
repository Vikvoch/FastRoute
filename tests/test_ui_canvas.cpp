// Tests for fr::ui::Canvas (map + route view, mouse tools) and fr::ui::MainWindow (layout smoke test).
#include <QDir>
#include <QTemporaryDir>
#include <QTimeZone>
#include <QMouseEvent>
#include <QPainter>
#include <QTableView>
#include <QStandardPaths>
#include <QtTest>

#include "core/AdjustedRoute.h"
#include "core/AdjustedRouteSegment.h"
#include "core/AdjustedWaypoint.h"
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
    void movesTheMap();
    void translator();
    void mainWindowScreenshot();

private:
    DocumentPtr createDocument();
    // `size` in pixels; the route needs no test data.
    DocumentPtr createLargeDocument(const QSize& size);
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

DocumentPtr UiCanvasTests::createLargeDocument(const QSize& size) {
    QTemporaryDir dir;
    const QString path = dir.filePath("route.gpx");
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) return nullptr;
    f.write("<?xml version=\"1.0\"?><gpx version=\"1.1\" creator=\"t\" xmlns=\"http://www.topografix.com/GPX/1/1\"><trk><trkseg>");
    const QDateTime start(QDate(2026, 5, 2), QTime(8, 30), QTimeZone::UTC);
    for (int i = 0; i < 4000; i++)
        f.write(QStringLiteral("<trkpt lat=\"%1\" lon=\"%2\"><time>%3</time></trkpt>")
                    .arg(50.0 + 0.01 * std::sin(i * 0.004), 0, 'f', 6).arg(16.0 + 0.015 * std::cos(i * 0.0061), 0, 'f', 6)
                    .arg(start.addSecs(i).toString(Qt::ISODate)).toUtf8());
    f.write("</trkseg></trk></gpx>");
    f.close();
    importers::GPXImporter importer;
    importer.setFileName(path);
    importer.import();
    if (!importer.importResult()->succeeded()) return nullptr;
    const RoutePtr route = importer.importResult()->route();
    auto laps = std::make_shared<LapCollection>();
    const DateTime t0 = route->firstWaypoint()->time();
    laps->add(std::make_shared<Lap>(t0, LapType::Start));
    for (int i = 1; i < 25; i++) laps->add(std::make_shared<Lap>(t0 + TimeSpan(i * 150LL * 10000000LL), LapType::Lap));
    laps->add(std::make_shared<Lap>(route->lastWaypoint()->time(), LapType::Stop));
    QImage image(size, QImage::Format_RGB32);
    image.fill(Qt::white);
    auto doc = std::make_shared<Document>(std::make_shared<Map>(image), route, laps, std::make_shared<DocumentSettings>());
    doc->initialize();
    return doc;
}

void UiCanvasTests::movesTheMap() {
    const DocumentPtr doc = createLargeDocument(QSize(4000, 3000));
    QVERIFY(doc);
    Canvas canvas;
    canvas.resize(900, 700);
    canvas.show();
    QVERIFY(QTest::qWaitForWindowExposed(&canvas));
    canvas.setDocument(doc);
    canvas.setCurrentSession((*doc->sessions())[0]);
    SessionCollection selected;
    selected.add(canvas.currentSession());
    canvas.setSelectedSessions(selected);
    canvas.init();
    canvas.setZoom(1.0);
    canvas.setCurrentMouseTool(Canvas::MouseTool::AdjustRoute);
    QWidget* panel = canvas.canvasPanel();
    const PointD center(2000, 1500);
    const auto place = [&] { return canvas.mapToPanel(center); };
    int actions = 0;
    connect(&canvas, &Canvas::actionPerformed, this, [&] { actions++; });

    // Another button pressed and released during the drag does not end it, and the tool stays.
    canvas.centerMap(center);
    QPoint before = place();
    const auto right = Qt::RightButton;
    sendMouse(panel, QEvent::MouseButtonPress, {400, 300}, right, right);
    sendMouse(panel, QEvent::MouseMove, {420, 310}, Qt::NoButton, right);
    for (const Qt::MouseButton other : {Qt::MiddleButton, Qt::LeftButton}) {
        sendMouse(panel, QEvent::MouseButtonPress, {420, 310}, other, right | other);
        sendMouse(panel, QEvent::MouseMove, {430, 320}, Qt::NoButton, right | other);
        sendMouse(panel, QEvent::MouseButtonRelease, {430, 320}, other, right);
    }
    sendMouse(panel, QEvent::MouseMove, {500, 350}, Qt::NoButton, right);
    QCOMPARE(place(), before + QPoint(100, 50));
    // The wheel scrolls from where the map is; the drag goes on from there.
    before = place();
    QWheelEvent wheel(QPointF(500, 350), panel->mapToGlobal(QPointF(500, 350)), QPoint(), QPoint(0, -120), right, Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(panel, &wheel);
    QCOMPARE(place(), before + QPoint(0, -10));
    sendMouse(panel, QEvent::MouseMove, {510, 350}, Qt::NoButton, right);
    QCOMPARE(place(), before + QPoint(10, -10));
    sendMouse(panel, QEvent::MouseButtonRelease, {510, 350}, right, Qt::NoButton);
    QCOMPARE(canvas.currentMouseTool(), Canvas::MouseTool::AdjustRoute);

    // A release that was not seen ends the drag at the next movement.
    before = place();
    sendMouse(panel, QEvent::MouseButtonPress, {400, 300}, right, right);
    sendMouse(panel, QEvent::MouseMove, {450, 300}, Qt::NoButton, Qt::NoButton);
    QCOMPARE(place(), before);
    QCOMPARE(canvas.currentMouseTool(), Canvas::MouseTool::AdjustRoute);

    // Only the left button moves the route, also when the whole map is visible.
    const PointD onRoute = canvas.currentSession()->adjustedRoute()->segments().front()->waypoints()[900]->location();
    for (const double zoom : {1.0, 0.25}) {
        canvas.setMinZoom(0.2);
        if (zoom < 1.0) canvas.zoomToFit();
        canvas.centerMap(onRoute);
        const QPoint p = canvas.mapToPanel(onRoute);
        for (const Qt::MouseButton button : {Qt::MiddleButton, Qt::RightButton}) {
            sendMouse(panel, QEvent::MouseMove, p, Qt::NoButton, Qt::NoButton);
            sendMouse(panel, QEvent::MouseButtonPress, p, button, button);
            sendMouse(panel, QEvent::MouseMove, p + QPoint(30, 30), Qt::NoButton, button);
            sendMouse(panel, QEvent::MouseButtonRelease, p + QPoint(30, 30), button, Qt::NoButton);
        }
        QCOMPARE(actions, 0);
        QVERIFY(canvas.currentSession()->handles().empty());
    }
}

void UiCanvasTests::translator() {
    ResxTranslator t;
    QVERIFY(t.loadLanguage("sv-SE"));
    QVERIFY(!t.translate("Whatever", "&File").isEmpty());
    QVERIFY(t.translate("Other", "&File") == t.translate("Main", "&File"));
    QVERIFY(t.loadLanguage("cs-CZ"));
    QCOMPARE(t.translate("Main", "Adjust route"), QStringLiteral("Přizpůsobit trasu"));
    QCOMPARE(t.translate("Main", "Edit event"), QStringLiteral("Upravit závod"));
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
