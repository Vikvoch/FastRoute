// End-to-end smoke test of the main window: drives menus/toolbars like a user, answers every modal
// dialog automatically (file dialogs get scripted paths), screenshots each dialog, and records any
// error message box. Uses real documents from testdata/ and Test_data/ (both git-ignored).
//
// Screenshots and outputs: %TEMP%/fastroute_smoke/  (log.txt lists every dialog seen)
#include <QtTest>

#include <QAbstractButton>
#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QTimer>
#include <QToolButton>
#include <QTreeView>
#include <deque>
#include <functional>

#include "core/AdjustedRoute.h"
#include "core/AdjustedRouteSegment.h"
#include "core/AdjustedWaypoint.h"
#include "core/ApplicationSettings.h"
#include "core/Document.h"
#include "core/LapCollection.h"
#include "core/Session.h"
#include "core/SessionCollection.h"
#include "ui/MainWindow.h"
#include "ui/Theme.h"
#include "ui/dialogs/CreateNewForm.h"
#include "ui/widgets/Canvas.h"

using namespace fr;
using namespace fr::ui;

namespace {
const QString kTestData = QStringLiteral(FR_TESTDATA_DIR);
QString userTestData(const QString& name) { return QDir(kTestData + "/../Test_data").absoluteFilePath(name); }
}  // namespace

namespace {
// Synthetic mouse event delivered straight to the canvas panel (hover detection needs real move events).
void sendMouse(QWidget* w, QEvent::Type type, const QPoint& pos, Qt::MouseButton button, Qt::MouseButtons buttons) {
    QMouseEvent e(type, QPointF(pos), w->mapToGlobal(QPointF(pos)), button, buttons, Qt::NoModifier);
    QApplication::sendEvent(w, &e);
}
void clickRoute(QWidget* panel, const QPoint& p) {
    sendMouse(panel, QEvent::MouseMove, p + QPoint(1, 0), Qt::NoButton, Qt::NoButton);
    sendMouse(panel, QEvent::MouseMove, p, Qt::NoButton, Qt::NoButton);
    sendMouse(panel, QEvent::MouseButtonPress, p, Qt::LeftButton, Qt::LeftButton);
    sendMouse(panel, QEvent::MouseButtonRelease, p, Qt::LeftButton, Qt::NoButton);
}
}  // namespace

class UiSmokeTests : public QObject {
    Q_OBJECT
public:
    UiSmokeTests();

private slots:
    void initTestCase();
    void openExportSaveReopen();
    void editingActions();
    void canvasTools();
    void settingsDialogs();
    void newDocumentWizard();
    void cleanupTestCase();

private:
    // Dialog automation -------------------------------------------------------
    void handleModal();
    void trigger(const QString& textOrToolTip);
    QString shot(QWidget* w, const QString& tag);
    QAction* findAction(const QString& textOrToolTip) const;
    void expectFile(const QString& path);
    bool openDoc(const QString& path);

    std::unique_ptr<MainWindow> window_;
    QDir out_;
    QTimer modalTimer_;
    std::deque<QString> savePaths_;   // answers for save file dialogs, in order
    std::deque<QString> openPaths_;   // answers for open file dialogs, in order
    QStringList log_;
    QStringList errors_;
    int shotNo_ = 0;
    QWidget* lastHandled_ = nullptr;
    std::function<void(QDialog*)> customHandler_;  // optional per-step override
};

UiSmokeTests::UiSmokeTests() {
    out_ = QDir(QDir::tempPath() + "/fastroute_smoke");
    out_.removeRecursively();
    QDir().mkpath(out_.path());
}

void UiSmokeTests::initTestCase() {
    QStandardPaths::setTestModeEnabled(true);  // never touch the user's real settings
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, true);
    theme::apply(*qApp);
    connect(&modalTimer_, &QTimer::timeout, this, &UiSmokeTests::handleModal);
    modalTimer_.start(250);
    auto settings = std::make_shared<ApplicationSettings>();
    window_ = std::make_unique<MainWindow>(settings);
    window_->resize(1600, 1000);
    window_->show();
    QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
    QTest::qWait(100);
    shot(window_.get(), "main_empty");
}

QString UiSmokeTests::shot(QWidget* w, const QString& tag) {
    const QString name = QString("%1_%2.png").arg(++shotNo_, 2, 10, QChar('0')).arg(tag);
    w->grab().save(out_.filePath(name));
    return name;
}

void UiSmokeTests::handleModal() {
    QWidget* modal = QApplication::activeModalWidget();
    if (!modal || modal == lastHandled_) return;
    auto* dlg = qobject_cast<QDialog*>(modal);
    if (!dlg) return;
    lastHandled_ = modal;
    const QString cls = modal->metaObject()->className();
    QString entry = cls + " \"" + modal->windowTitle() + "\" -> " + shot(modal, QString(cls).replace("::", "_"));

    if (auto* fd = qobject_cast<QFileDialog*>(dlg)) {
        auto& queue = fd->acceptMode() == QFileDialog::AcceptSave ? savePaths_ : openPaths_;
        if (queue.empty()) {
            errors_ << "Unexpected file dialog: " + fd->windowTitle();
            fd->reject();
        } else {
            const QString path = queue.front();
            queue.pop_front();
            // Pick the name filter that matches the extension so format selection logic is exercised.
            const QString ext = QFileInfo(path).suffix().toLower();
            for (const QString& f : fd->nameFilters())
                if (f.contains("*." + ext, Qt::CaseInsensitive)) { fd->selectNameFilter(f); break; }
            fd->selectFile(path);
            entry += "  file=" + QFileInfo(path).fileName();
            QTimer::singleShot(50, fd, [fd, path]() {
                // Type the name like a user would: directory + file name edit.
                fd->setDirectory(QFileInfo(path).absolutePath());
                if (auto* edit = fd->findChild<QLineEdit*>("fileNameEdit")) edit->setText(QFileInfo(path).fileName());
                else fd->selectFile(path);
                QMetaObject::invokeMethod(fd, "accept");
            });
        }
    } else if (auto* mb = qobject_cast<QMessageBox*>(dlg)) {
        entry += "  text=" + mb->text().simplified().left(160);
        if (mb->icon() == QMessageBox::Critical || mb->icon() == QMessageBox::Warning) errors_ << entry;
        // Questions such as "save changes?": answer No so the test never blocks.
        QAbstractButton* b = mb->button(QMessageBox::No);
        if (!b) b = mb->button(QMessageBox::Ok);
        if (b) QTimer::singleShot(0, b, &QAbstractButton::click);
        else QTimer::singleShot(0, mb, &QMessageBox::reject);
    } else if (cls.contains("ExceptionMessageBox")) {
        errors_ << entry;
        QTimer::singleShot(0, dlg, &QDialog::reject);
    } else if (customHandler_) {
        auto h = customHandler_;
        customHandler_ = nullptr;
        QTimer::singleShot(0, dlg, [h, dlg]() { h(dlg); });
    } else {
        QTimer::singleShot(0, dlg, &QDialog::accept);
    }
    log_ << entry;
}

QAction* UiSmokeTests::findAction(const QString& t) const {
    const auto actions = window_->findChildren<QAction*>();
    for (QAction* a : actions)
        if (QString(a->text()).remove('&') == QString(t).remove('&')) return a;
    for (QAction* a : actions)
        if (a->toolTip().startsWith(t)) return a;
    return nullptr;
}

void UiSmokeTests::trigger(const QString& t) {
    lastHandled_ = nullptr;
    if (QAction* a = findAction(t)) {
        QVERIFY2(a->isEnabled(), qPrintable("Action disabled: " + t));
        log_ << "== " + t;
        a->trigger();
    } else {
        // Plain buttons in the toolbars (tool buttons not backed by an action).
        for (auto* b : window_->findChildren<QAbstractButton*>())
            if (b->toolTip().startsWith(t) && b->isVisible()) {
                log_ << "== " + t + " (button)";
                b->click();
                QTest::qWait(300);
                return;
            }
        QFAIL(qPrintable("No action or button: " + t));
    }
    QTest::qWait(300);
}

void UiSmokeTests::expectFile(const QString& path) {
    QFileInfo fi(path);
    QVERIFY2(fi.exists() && fi.size() > 0, qPrintable("Missing/empty output: " + path));
}

bool UiSmokeTests::openDoc(const QString& path) {
    lastHandled_ = nullptr;
    return window_->openDocumentWithFileName(path, false);
}

// ---------------------------------------------------------------------------
void UiSmokeTests::openExportSaveReopen() {
    QVERIFY(openDoc(kTestData + "/kamensky_h16c.qrt"));
    QTest::qWait(500);
    shot(window_.get(), "main_qrt");

    savePaths_ = {out_.filePath("export.jpg")};
    trigger("Image...");
    expectFile(out_.filePath("export.jpg"));

    savePaths_ = {out_.filePath("export.png")};
    trigger("Image...");
    expectFile(out_.filePath("export.png"));

    savePaths_ = {out_.filePath("export.gpx")};
    trigger("GPX...");
    expectFile(out_.filePath("export.gpx"));

    savePaths_ = {out_.filePath("export.kmz")};
    trigger("KMZ...");
    expectFile(out_.filePath("export.kmz"));

    savePaths_ = {out_.filePath("routedata.xml")};
    trigger("Route data...");
    expectFile(out_.filePath("routedata.xml"));

    savePaths_ = {out_.filePath("saved.qrt")};
    trigger("Save as...");
    expectFile(out_.filePath("saved.qrt"));

    // Reopen what we wrote: the .qrt and the QuickRoute JPEG must both load as documents.
    QVERIFY2(openDoc(out_.filePath("saved.qrt")), "reopen saved.qrt");
    QCOMPARE(window_->canvas()->document()->sessions()->count(), 1);
    QVERIFY2(openDoc(out_.filePath("export.jpg")), "reopen exported QuickRoute JPEG");
    QCOMPARE(window_->canvas()->document()->sessions()->count(), 1);

    // Open through the File > Open dialog as well, with a QuickRoute JPEG from the original app.
    openPaths_ = {kTestData + "/vrchlabi_export.jpg"};
    trigger("Open...");
    QVERIFY(window_->canvas()->document() != nullptr);
    shot(window_.get(), "main_jpeg");
}

void UiSmokeTests::editingActions() {
    QVERIFY(openDoc(kTestData + "/choceň_ko-p3-2.qrt"));
    trigger("Change start time...");
    trigger("Undo");
    trigger("Redo");
    trigger("Undo");
    if (QAction* a = findAction("Export histogram"); a && a->isEnabled()) {
        savePaths_ = {out_.filePath("histogram.png")};
        trigger("Export histogram");
    } else {
        log_ << "Export histogram disabled (no histogram data)";
    }
}

void UiSmokeTests::canvasTools() {
    QVERIFY(openDoc(kTestData + "/choceň_ko-p3-2.qrt"));
    Canvas* canvas = window_->canvas();
    SessionPtr session = canvas->currentSession();
    QVERIFY(session);
    // Copy the locations: the adjusted route is rebuilt by every edit/undo, invalidating references.
    std::vector<PointD> wps;
    for (const auto& w : session->adjustedRoute()->segments().front()->waypoints()) wps.push_back(w->location());
    QVERIFY(wps.size() > 20);
    const int lapsBefore = session->laps()->count();

    // Lap tool: click on the route adds a split time.
    canvas->setCurrentMouseTool(Canvas::MouseTool::Lap);
    canvas->centerMap(wps[wps.size() / 3]);
    QTest::qWait(300);
    QPoint p = canvas->mapToPanel(wps[wps.size() / 3]);
    log_ << QString("lap click at %1,%2 in panel %3x%4").arg(p.x()).arg(p.y())
                .arg(canvas->canvasPanel()->width()).arg(canvas->canvasPanel()->height());
    clickRoute(canvas->canvasPanel(), p);
    QTest::qWait(300);
    log_ << QString("laps %1 -> %2").arg(lapsBefore).arg(session->laps()->count());
    QVERIFY2(session->laps()->count() == lapsBefore + 1, "Lap tool did not add a lap (route point may be off-screen)");
    if (auto* tree = qobject_cast<QTreeView*>(window_->lapGrid())) {
        tree->expand(tree->model()->index(0, 0));  // split details on separate lines
        QTest::qWait(100);
    }
    shot(window_.get(), "lap_expanded");
    trigger("Undo");
    QCOMPARE(session->laps()->count(), lapsBefore);

    // Cut tool: opens RouteCutForm.
    canvas->setCurrentMouseTool(Canvas::MouseTool::Cut);
    lastHandled_ = nullptr;
    canvas->centerMap(wps[wps.size() / 2]);
    QTest::qWait(300);
    p = canvas->mapToPanel(wps[wps.size() / 2]);
    clickRoute(canvas->canvasPanel(), p);
    QTest::qWait(500);
    shot(window_.get(), "after_cut");
    trigger("Undo");
    canvas->setCurrentMouseTool(Canvas::MouseTool::Pointer);
}

void UiSmokeTests::settingsDialogs() {
    QVERIFY(openDoc(kTestData + "/choceň_ko-p3-2.qrt"));
    trigger("Set the color range interval");
    trigger("Route line edge color");
    trigger("About...");
    // Cancel the language dialog: accepting may ask for a restart.
    customHandler_ = [](QDialog* d) { d->reject(); };
    trigger("Language...");
}

void UiSmokeTests::newDocumentWizard() {
    const QString map = userTestData("Slatina NOPB.jpg");
    const QString route = userTestData("Afternoon_Run.gpx");
    if (!QFile::exists(map) || !QFile::exists(route)) QSKIP("Test_data/ files not present");
    customHandler_ = [this, map, route](QDialog* d) {
        auto* form = qobject_cast<CreateNewForm*>(d);
        if (!form) { errors_ << "Expected CreateNewForm, got " + QString(d->metaObject()->className()); d->reject(); return; }
        form->setMapImageFileName(map);
        form->setRouteFromFile(true);
        form->setRouteFileName(route);
        QTest::qWait(1500);  // map loading may be asynchronous
        shot(form, "create_new_filled");
        log_ << "CreateNewForm size label: " + form->imageSizeLabelText();
        for (auto* b : form->findChildren<QPushButton*>())
            if (QString(b->text()).remove('&') == "OK") { b->click(); return; }
        errors_ << "CreateNewForm: no OK button";
        d->reject();
    };
    trigger("New...");
    QTest::qWait(1500);
    DocumentPtr doc = window_->canvas()->document();
    QVERIFY2(doc != nullptr, "New document was not created");
    QVERIFY(doc->sessions()->count() == 1);
    shot(window_.get(), "main_new_document");

    savePaths_ = {out_.filePath("new_document.qrt")};
    trigger("Save as...");
    expectFile(out_.filePath("new_document.qrt"));
    QVERIFY(openDoc(out_.filePath("new_document.qrt")));
}

void UiSmokeTests::cleanupTestCase() {
    modalTimer_.stop();
    QFile f(out_.filePath("log.txt"));
    if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream ts(&f);
        for (const QString& l : log_) ts << l << Qt::endl;
        ts << Qt::endl << "ERRORS:" << Qt::endl;
        for (const QString& e : errors_) ts << e << Qt::endl;
    }
    window_->setDocumentChangedForTest(false);
    window_->close();
    window_.reset();
    QVERIFY2(errors_.isEmpty(), qPrintable(errors_.join("\n")));
}

QTEST_MAIN(UiSmokeTests)
#include "test_ui_smoke.moc"
