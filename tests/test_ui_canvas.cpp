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
    void zoomsAtTheCursor();
    void handlesWhenZoomedOut();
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
    QVERIFY((canvas.mapToPanel(PointD(800, 700)) - before - QPoint(50, 30)).manhattanLength() <= 1);  // whole pixels of the display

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

void UiCanvasTests::zoomsAtTheCursor() {
    const DocumentPtr doc = createLargeDocument(QSize(4000, 3000));
    QVERIFY(doc);
    Canvas canvas;
    canvas.resize(900, 700);
    canvas.setMinZoom(0.1);
    canvas.setMaxZoom(4.0);
    canvas.setDocument(doc);
    canvas.setCurrentSession((*doc->sessions())[0]);
    canvas.show();
    QApplication::processEvents();
    QWidget* panel = canvas.canvasPanel();
    const auto wheel = [&](const QPoint& pos, int delta) {
        QWheelEvent e(QPointF(pos), panel->mapToGlobal(QPointF(pos)), QPoint(), QPoint(0, delta), Qt::NoButton, Qt::ControlModifier,
                      Qt::NoScrollPhase, false);
        QApplication::sendEvent(panel, &e);
    };
    const PointD place(1800, 1300);
    canvas.setZoom(1.0);
    canvas.centerMap(PointD(2000, 1500));
    const QPoint cursor = canvas.mapToPanel(place);
    QVERIFY(panel->rect().contains(cursor));
    QVERIFY((cursor - panel->rect().center()).manhattanLength() > 300);

    // In and out again: the place under the cursor stays there.
    for (const int delta : {120, 120, 120, -120, -120, -120, -120, -120}) {
        const double before = canvas.zoom();
        wheel(cursor, delta);
        QVERIFY(delta > 0 ? canvas.zoom() > before : canvas.zoom() < before);
        QVERIFY2((canvas.mapToPanel(place) - cursor).manhattanLength() <= 6, qPrintable(QString::number(canvas.zoom())));
    }

    // The zoom tools do the same with a click.
    for (const Canvas::MouseTool tool : {Canvas::MouseTool::ZoomIn, Canvas::MouseTool::ZoomOut}) {
        canvas.setCurrentMouseTool(tool);
        const double before = canvas.zoom();
        const QPoint at = canvas.mapToPanel(place);
        sendMouse(panel, QEvent::MouseButtonPress, at, Qt::LeftButton, Qt::LeftButton);
        sendMouse(panel, QEvent::MouseButtonRelease, at, Qt::LeftButton, Qt::NoButton);
        QVERIFY(canvas.zoom() != before);
        QVERIFY((canvas.mapToPanel(place) - at).manhattanLength() <= 2);
    }

    // From the whole map in the window, with empty space around it.
    canvas.setZoom(0.2);
    const QPoint small = canvas.mapToPanel(place);
    wheel(small, 120);
    QVERIFY((canvas.mapToPanel(place) - small).manhattanLength() <= 60);  // held back by the edges of the map
}

void UiCanvasTests::handlesWhenZoomedOut() {
    const DocumentPtr doc = createLargeDocument(QSize(4000, 3000));
    QVERIFY(doc);
    Canvas canvas;
    canvas.resize(1100, 850);
    canvas.show();
    QVERIFY(QTest::qWaitForWindowExposed(&canvas));
    canvas.setDocument(doc);
    const SessionPtr session = (*doc->sessions())[0];
    canvas.setCurrentSession(session);
    SessionCollection selected;
    selected.add(session);
    canvas.setSelectedSessions(selected);
    canvas.init();
    canvas.setCurrentMouseTool(Canvas::MouseTool::AdjustRoute);
    QWidget* panel = canvas.canvasPanel();
    const auto drag = [&](const QPoint& from, const QPoint& to) {
        sendMouse(panel, QEvent::MouseMove, from, Qt::NoButton, Qt::NoButton);
        sendMouse(panel, QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton);
        sendMouse(panel, QEvent::MouseMove, to, Qt::NoButton, Qt::LeftButton);
        sendMouse(panel, QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton);
    };
    canvas.setZoom(0.25);
    const auto& waypoints = session->adjustedRoute()->segments().front()->waypoints();
    const QPoint start = canvas.mapToPanel(waypoints[waypoints.size() / 3]->location());
    const size_t handlesBefore = session->handles().size();
    drag(start, start + QPoint(10, 10));
    QCOMPARE(session->handles().size(), handlesBefore + 1);
    HandlePtr handle;
    const auto distance = [&](const HandlePtr& h) { return (canvas.mapToPanel(h->location()) - start - QPoint(10, 10)).manhattanLength(); };
    for (const auto& h : session->handles())
        if (!handle || distance(h) < distance(handle)) handle = h;
    QVERIFY(distance(handle) <= 2);

    // The handle is blue with a white rim, and gets smaller more slowly than the map when it is zoomed out.
    for (const double zoom : {1.0, 0.5, 0.25}) {
        canvas.setZoom(zoom);
        canvas.centerMap(handle->location());
        const QImage image = panel->grab().toImage();
        QVERIFY(image.save(QDir(outDir()).filePath(QStringLiteral("handle_%1.png").arg(zoom))));
        const double ratio = image.devicePixelRatio();
        const QPointF center = canvas.mapToPanel(handle->location());
        const double rim = 6.0 * std::pow(zoom, 0.35);
        const auto colorAt = [&](double dx) { return image.pixelColor(((center + QPointF(dx, 0)) * ratio).toPoint()); };
        for (const double dx : {-2.0, 0.0, 2.0}) QVERIFY2(colorAt(dx).blue() > 200 && colorAt(dx).red() < 60, qPrintable(QString::number(zoom)));
        // The rim is narrow and the position is rounded: within a pixel of its place.
        const auto isWhite = [&](double dx) { return colorAt(dx).red() > 180 && colorAt(dx).green() > 180; };
        for (const double dx : {-rim, rim}) QVERIFY2(isWhite(dx - 1.0) || isWhite(dx) || isWhite(dx + 1.0), qPrintable(QString::number(zoom)));
        // Not larger than that.
        for (const double dx : {-rim - 4.0, rim + 4.0}) QVERIFY2(colorAt(dx).blue() - colorAt(dx).red() < 60, qPrintable(QString::number(zoom)));
    }

    // It can be grabbed anywhere on it, instead of adding another one.
    const QPoint grab = canvas.mapToPanel(handle->location()) + QPoint(0, 4);
    drag(grab, grab + QPoint(20, 0));
    QCOMPARE(session->handles().size(), handlesBefore + 1);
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

    // The map follows with the next refresh of the display, on whole pixels of it.
    const auto isAt = [&](const QPoint& p) { return (place() - p).manhattanLength() <= 1; };

    // Right button and wheel move the map. Another button pressed and released meanwhile does not end it.
    for (const Qt::MouseButton button : {Qt::RightButton, Qt::MiddleButton}) {
        canvas.centerMap(center);
        QPoint before = place();
        sendMouse(panel, QEvent::MouseButtonPress, {400, 300}, button, button);
        sendMouse(panel, QEvent::MouseMove, {420, 310}, Qt::NoButton, button);
        QTRY_VERIFY(isAt(before + QPoint(20, 10)));
        for (const Qt::MouseButton other : {Qt::MiddleButton, Qt::LeftButton, Qt::RightButton}) {
            if (other == button) continue;
            sendMouse(panel, QEvent::MouseButtonPress, {420, 310}, other, button | other);
            sendMouse(panel, QEvent::MouseMove, {430, 320}, Qt::NoButton, button | other);
            sendMouse(panel, QEvent::MouseButtonRelease, {430, 320}, other, button);
        }
        sendMouse(panel, QEvent::MouseMove, {500, 350}, Qt::NoButton, button);
        QTRY_VERIFY(isAt(before + QPoint(100, 50)));
        // Turning the wheel scrolls from where the mouse has moved the map; the drag goes on from there.
        sendMouse(panel, QEvent::MouseMove, {520, 350}, Qt::NoButton, button);
        QWheelEvent wheel(QPointF(520, 350), panel->mapToGlobal(QPointF(520, 350)), QPoint(), QPoint(0, -120), button, Qt::NoModifier, Qt::NoScrollPhase, false);
        QApplication::sendEvent(panel, &wheel);
        QVERIFY(isAt(before + QPoint(120, 40)));
        sendMouse(panel, QEvent::MouseMove, {540, 350}, Qt::NoButton, button);
        // The release moves the map to its position without waiting.
        sendMouse(panel, QEvent::MouseButtonRelease, {560, 350}, button, Qt::NoButton);
        QVERIFY(isAt(before + QPoint(160, 40)));
        QTest::qWait(50);
        QVERIFY(isAt(before + QPoint(160, 40)));
        QCOMPARE(canvas.currentMouseTool(), Canvas::MouseTool::AdjustRoute);

        // A release that was not seen ends the drag at the next movement.
        before = place();
        sendMouse(panel, QEvent::MouseButtonPress, {400, 300}, button, button);
        sendMouse(panel, QEvent::MouseMove, {450, 300}, Qt::NoButton, Qt::NoButton);
        sendMouse(panel, QEvent::MouseMove, {470, 300}, Qt::NoButton, button);
        QTest::qWait(50);
        QCOMPARE(place(), before);
    }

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
