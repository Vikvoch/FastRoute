// The "Add event" workflow in the real main window, with a local server in place of ORIS.
// With FR_ORIS_LIVE=1 and Test_data/ present, liveOris() also runs against the real ORIS.
#include <QtTest>

#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QFileDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolButton>
#include <QUrlQuery>

#include <functional>

#include "core/AdjustedRoute.h"
#include "core/AdjustedRouteSegment.h"
#include "core/AdjustedWaypoint.h"
#include "core/ApplicationSettings.h"
#include "core/Document.h"
#include "core/Handle.h"
#include "core/Map.h"
#include "core/Route.h"
#include "core/RouteSegment.h"
#include "core/Session.h"
#include "core/SessionCollection.h"
#include "core/Waypoint.h"
#include "newformats_samples.h"
#include "ui/MainWindow.h"
#include "ui/dialogs/ImageManipulator.h"
#include "ui/Theme.h"
#include "ui/dialogs/AddEventForm.h"
#include "ui/dialogs/CreateNewForm.h"
#include "ui/widgets/Canvas.h"

#ifdef Q_OS_WIN
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#endif

using namespace fr;
using namespace fr::ui;

namespace {

// Minimal HTTP server: answers by "method" and "id", optionally holding back getEvent replies.
class FakeOris : public QTcpServer {
public:
    QHash<QString, QByteArray> replies;
    QStringList requests;
    bool holdDetails = false;
    std::vector<std::function<void()>> held;

    FakeOris() {
        connect(this, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket* s = nextPendingConnection()) {
                connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
                connect(s, &QTcpSocket::readyRead, s, [this, s] {
                    const QByteArray request = s->readAll();
                    const QString target = QString::fromLatin1(request.split(' ').value(1));
                    requests << target;
                    const QUrlQuery q(QUrl(target).query());
                    const QString key = q.queryItemValue("method") + q.queryItemValue("id");
                    const auto send = [s, body = replies.value(key)] {
                        s->write("HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body);
                        s->disconnectFromHost();
                    };
                    if (holdDetails && key.startsWith("getEvent") && key != "getEventList") held.push_back(send);
                    else send();
                });
            }
        });
    }
    void release() {
        holdDetails = false;
        for (const auto& f : held) f();
        held.clear();
    }
};

QByteArray gpx() {
    QByteArray points;
    const QDateTime t0(QDate(2026, 5, 2), QTime(8, 30), QTimeZone::UTC);
    for (int i = 0; i < 60; i++)
        points += QStringLiteral("<trkpt lat=\"%1\" lon=\"%2\"><time>%3</time></trkpt>")
                      .arg(50.0 + i * 0.0002, 0, 'f', 6).arg(16.0 + i * 0.0001, 0, 'f', 6).arg(t0.addSecs(i * 10).toString(Qt::ISODate)).toUtf8();
    return "<?xml version=\"1.0\"?><gpx version=\"1.1\" creator=\"t\" xmlns=\"http://www.topografix.com/GPX/1/1\"><trk><trkseg>" + points + "</trkseg></trk></gpx>";
}

QByteArray eventObject(const QString& id, const QString& place, const QString& lat) {
    return QStringLiteral("{\"ID\": \"%1\", \"Name\": \"Race %1\", \"Date\": \"2026-05-02\", \"Place\": \"%2\", \"GPSLat\": \"%3\", \"GPSLon\": \"16.0\","
                          " \"Org1\": {\"Name\": \"OK Test\"}, \"Org2\": [], \"Level\": {\"ShortName\": \"OŽ\"}, \"Discipline\": {\"ShortName\": \"MD\"}, \"Regions\": {\"Region_A\": {\"Name\": \"Region %1\"}},"
                          " \"Map\": \"Oris Map %1, 1:10000\", \"StartTime\": \"10:00\", \"Classes\": {\"Class_1\": {\"Name\": \"H21\"}, \"Class_2\": {\"Name\": \"D21\"}}}")
        .arg(id, place, lat).toUtf8();
}

#ifdef Q_OS_WIN
// A real drop: Explorer's kind of data object, delivered to the drop target Windows has for the window.
// Returns the effect the window offers while the files are dragged over it (DROPEFFECT_NONE: refused).
DWORD dropFromExplorer(QWidget* window, const QPoint& pos, const QStringList& files) {
    auto* target = static_cast<IDropTarget*>(GetPropW(reinterpret_cast<HWND>(window->winId()), L"OleDropTargetInterface"));
    if (!target) return DROPEFFECT_NONE;
    std::vector<PIDLIST_ABSOLUTE> ids;
    for (const QString& f : files) ids.push_back(ILCreateFromPathW(reinterpret_cast<const wchar_t*>(QDir::toNativeSeparators(f).utf16())));
    IShellItemArray* items = nullptr;
    IDataObject* data = nullptr;
    SHCreateShellItemArrayFromIDLists(static_cast<UINT>(ids.size()), const_cast<LPCITEMIDLIST*>(ids.data()), &items);
    if (items) items->BindToHandler(nullptr, BHID_DataObject, IID_IDataObject, reinterpret_cast<void**>(&data));
    DWORD offered = DROPEFFECT_NONE;
    if (data) {
        const QPoint p = (window->mapToGlobal(pos) * window->devicePixelRatio());
        const POINTL pt{p.x(), p.y()};
        const DWORD all = DROPEFFECT_COPY | DROPEFFECT_MOVE | DROPEFFECT_LINK;
        DWORD effect = all;
        target->DragEnter(data, MK_LBUTTON, pt, &effect);
        for (int i = 0; i < 3; i++) {
            QCoreApplication::processEvents();
            effect = all;
            target->DragOver(MK_LBUTTON, POINTL{pt.x + i, pt.y}, &effect);
        }
        offered = effect;
        effect = all;
        if (offered != DROPEFFECT_NONE) target->Drop(data, 0, POINTL{pt.x + 2, pt.y}, &effect);
        else target->DragLeave();
        data->Release();
    }
    if (items) items->Release();
    for (auto id : ids) ILFree(id);
    return offered;
}
#endif

template <typename T>
T* field(QWidget* w, const char* name) { return w->findChild<T*>(QLatin1String(name)); }

}  // namespace

class UiAddEventTests : public QObject {
    Q_OBJECT
    FakeOris server_;
    std::unique_ptr<QTemporaryDir> dir_;
    ApplicationSettingsPtr settings_;
    std::unique_ptr<MainWindow> window_;
    QString map_, route_, database_;

    // Runs the workflow; `steps` drives the open dialog.
    void addEvent(const std::function<void(AddEventForm*)>& steps) {
        bool ran = false;
        QTimer::singleShot(0, this, [&] {
            QTRY_VERIFY(qobject_cast<AddEventForm*>(QApplication::activeModalWidget()));
            auto* form = qobject_cast<AddEventForm*>(QApplication::activeModalWidget());
            ran = true;
            steps(form);
            if (QTest::currentTestFailed()) form->reject();
        });
        for (QAction* a : window_->actions())
            if (a->shortcut() == QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_N)) a->trigger();
        QVERIFY(ran);
    }
    static void drop(AddEventForm* form, const QStringList& files) {
        QMimeData data;
        QList<QUrl> urls;
        for (const QString& f : files) urls << QUrl::fromLocalFile(f);
        data.setUrls(urls);
        QDragEnterEvent enter(QPoint(5, 5), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(form, &enter);
        QVERIFY(enter.isAccepted());
        QDropEvent e(QPointF(5, 5), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(form, &e);
    }
    QAction* saveAction() const {
        for (QAction* a : window_->actions())
            if (a->shortcut() == QKeySequence(Qt::CTRL | Qt::Key_S)) return a;
        return nullptr;
    }

private slots:
    void initTestCase() {
        QStandardPaths::setTestModeEnabled(true);  // never touch the user's real settings
        QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, true);
        theme::apply(*qApp);
        QVERIFY(server_.listen(QHostAddress::LocalHost));
    }

    void init() {
        qputenv("FR_ORIS_URL", QStringLiteral("http://127.0.0.1:%1/API/").arg(server_.serverPort()).toLatin1());
        const QByteArray nearest = eventObject("1", "Jinolice", "50.001"), distant = eventObject("2", "Plumlov", "50.05");
        server_.replies = {{"getEventList", "{\"Status\": \"OK\", \"Data\": {\"Event_2\": " + distant + ", \"Event_1\": " + nearest + "}}"},
                           {"getEvent1", "{\"Status\": \"OK\", \"Data\": " + nearest + "}"},
                           {"getEvent2", "{\"Status\": \"OK\", \"Data\": " + distant + "}"}};
        server_.requests.clear();
        dir_ = std::make_unique<QTemporaryDir>();
        database_ = dir_->filePath("database");
        QDir().mkpath(database_);
        map_ = dir_->filePath("Les H21.png");
        route_ = dir_->filePath("run.gpx");
        QImage image(400, 300, QImage::Format_RGB32);
        image.fill(Qt::white);
        QVERIFY(image.save(map_));
        QFile f(route_);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(gpx());
        f.close();
        settings_ = std::make_shared<ApplicationSettings>();
        settings_->setDatabaseFolder(database_);
        window_ = std::make_unique<MainWindow>(settings_);
        window_->resize(1200, 800);
        window_->show();
        QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
    }
    void cleanup() {
        if (window_) window_->setDocumentChangedForTest(false);
        window_.reset();
    }

    void createsOpensAndSaves() {
        addEvent([this](AddEventForm* form) {
            QVERIFY(!field<QPushButton>(form, "create")->isEnabled());
            drop(form, {map_, route_});
            QTRY_COMPARE(field<QLineEdit>(form, "place")->text(), QStringLiteral("Jinolice"));
            QTRY_COMPARE(field<QComboBox>(form, "category")->currentText(), QStringLiteral("H21"));
            QCOMPARE(field<QLineEdit>(form, "mapName")->text(), QStringLiteral("Les"));
            QCOMPARE(field<QComboBox>(form, "level")->currentText(), QStringLiteral("OŽ"));
            QCOMPARE(field<QComboBox>(form, "discipline")->currentText(), QStringLiteral("MD"));
            QCOMPARE(field<QLineEdit>(form, "organiser")->text(), QStringLiteral("OK Test"));
            QCOMPARE(field<QDateEdit>(form, "date")->date(), QDate(2026, 5, 2));
            QCOMPARE(field<QComboBox>(form, "match")->count(), 3);
            QVERIFY(field<QLabel>(form, "preview")->text().contains(QStringLiteral("2026_05_02 OŽ Jinolice")));
            // The position of the route is not sent.
            for (const QString& r : server_.requests) QVERIFY(!r.contains("50.0") && !r.contains("16.0"));
            form->grab().save(QDir::temp().filePath("fastroute_addevent.png"));
            field<QPushButton>(form, "create")->click();
        });
        const QDir folder(database_ + QStringLiteral("/2026_05_02 OŽ Jinolice"));
        QCOMPARE(folder.entryList(QDir::Files, QDir::Name), QStringList({"Les H21.png", "event.json", "run.gpx"}));
        QVERIFY(window_->canvas()->document());
        QVERIFY(window_->documentChanged());
        // Ctrl+S writes the .qrt into the event folder without asking (a dialog would block the test).
        saveAction()->trigger();
        QVERIFY(folder.exists("Les H21.qrt"));
        QCOMPARE(QFileInfo(window_->canvas()->document()->fileName()), QFileInfo(folder.filePath("Les H21.qrt")));
        QVERIFY(!window_->documentChanged());

        // A second event that day renames the first folder; the recent documents follow.
        addEvent([this](AddEventForm* form) {
            drop(form, {route_});
            drop(form, {map_});
            QTRY_COMPARE(field<QLineEdit>(form, "place")->text(), QStringLiteral("Jinolice"));
            QVERIFY(field<QLabel>(form, "status")->text().contains(QStringLiteral("2026_05_02 OŽ Jinolice")));  // already in the database
            field<QComboBox>(form, "match")->setCurrentIndex(1);
            emit field<QComboBox>(form, "match")->activated(1);
            QCOMPARE(field<QLineEdit>(form, "place")->text(), QStringLiteral("Plumlov"));
            QVERIFY(field<QLabel>(form, "status")->text().isEmpty());
            field<QPushButton>(form, "create")->click();
        });
        QCOMPARE(QDir(database_).entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name),
                 QStringList({QStringLiteral("2026_05_02-1 OŽ Jinolice"), QStringLiteral("2026_05_02-2 OŽ Plumlov")}));
        QVERIFY(QFile::exists(settings_->recentDocumentFileNames().at(0)));
        QVERIFY(settings_->recentDocumentFileNames().at(0).contains("2026_05_02-1"));
    }

    void createsAnEventWithSeveralMaps() {
        const QString second = dir_->filePath("Les H21 2.png"), tenth = dir_->filePath("Les H21 10.png");
        QVERIFY(QImage(410, 300, QImage::Format_RGB32).save(second) && QImage(420, 300, QImage::Format_RGB32).save(tenth));
        std::vector<QStringList> started;
        window_->startInstance = [&](const QStringList& args) {
            started.push_back(args);
            return true;
        };
        addEvent([&](AddEventForm* form) {
            drop(form, {tenth, route_, second, map_});
            QTRY_COMPARE(field<QLineEdit>(form, "place")->text(), QStringLiteral("Jinolice"));
            QCOMPARE(field<QLineEdit>(form, "mapFile")->text(), QStringLiteral("Les H21.png, Les H21 2.png, Les H21 10.png"));
            QTRY_COMPARE(field<QComboBox>(form, "category")->currentText(), QStringLiteral("H21"));
            QCOMPARE(field<QLineEdit>(form, "mapName")->text(), QStringLiteral("Les"));
            field<QPushButton>(form, "create")->click();
        });
        const QDir folder(database_ + QStringLiteral("/2026_05_02 OŽ Jinolice"));
        QCOMPARE(folder.entryList(QDir::Files, QDir::Name), QStringList({"Les H21 2.png", "Les H21 3.png", "Les H21.png", "event.json", "run.gpx"}));
        QCOMPARE(database::readEvent(folder.path()).maps.size(), size_t(3));
        // This window has the first map and another FastRoute is started for each of the others, all with the whole route.
        QCOMPARE(started.size(), size_t(2));
        for (int i = 0; i < 3; i++) {
            if (i > 0) window_->handleCommandLine(started[static_cast<size_t>(i) - 1]);
            QCOMPARE(window_->canvas()->document()->map()->image().width(), 400 + i * 10);
            QCOMPARE(window_->canvas()->currentSession()->route()->segments().at(0)->waypoints().size(), size_t(60));
            saveAction()->trigger();
        }
        QCOMPARE(folder.entryList({"*.qrt"}, QDir::Files, QDir::Name), QStringList({"Les H21 2.qrt", "Les H21 3.qrt", "Les H21.qrt"}));
    }

#ifdef Q_OS_WIN
    void acceptsDropsFromExplorer() {
        addEvent([this](AddEventForm* form) {
            QVERIFY(QTest::qWaitForWindowExposed(form));
            QStringList failed;
            for (QWidget* w : form->findChildren<QWidget*>()) {
                if (!w->isVisible() || w->window() != form) continue;
                field<QLineEdit>(form, "mapFile")->clear();
                field<QLineEdit>(form, "routeFile")->clear();
                const auto filled = [form] {
                    return !field<QLineEdit>(form, "mapFile")->text().isEmpty() && !field<QLineEdit>(form, "routeFile")->text().isEmpty();
                };
                const DWORD effect = dropFromExplorer(form, w->mapTo(form, w->rect().center()), {map_, route_});
                if (effect != DROPEFFECT_COPY || !QTest::qWaitFor(filled, 2000))
                    failed << QStringLiteral("%1 %2 effect %3").arg(w->metaObject()->className(), w->objectName()).arg(effect);
            }
            const QByteArray message = failed.join("; ").toLocal8Bit();
            QVERIFY2(failed.isEmpty(), message.constData());
            form->reject();
        });
    }

    void dropOnMainWindowAddsAnEvent() {
        bool ran = false;
        dropFromExplorer(window_.get(), window_->rect().center(), {map_, route_});
        QTimer::singleShot(0, this, [&] {
            QTRY_VERIFY(qobject_cast<AddEventForm*>(QApplication::activeModalWidget()));
            auto* form = qobject_cast<AddEventForm*>(QApplication::activeModalWidget());
            QTest::qWaitFor([form] { return !field<QLineEdit>(form, "routeFile")->text().isEmpty(); });
            ran = field<QLineEdit>(form, "routeFile")->text() == QDir::toNativeSeparators(route_) &&
                  field<QLineEdit>(form, "mapFile")->text() == QDir::toNativeSeparators(map_);
            form->reject();
        });
        QTRY_VERIFY(ran);
    }
#endif

    void acceptsPathsAsText() {
        addEvent([this](AddEventForm* form) {
            QMimeData data;
            data.setText(map_ + "\n" + QUrl::fromLocalFile(route_).toString());
            QDragEnterEvent enter(QPoint(5, 5), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(form, &enter);
            QVERIFY(enter.isAccepted());
            QDropEvent e(QPointF(5, 5), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(form, &e);
            QTRY_VERIFY(!field<QLineEdit>(form, "routeFile")->text().isEmpty());
            QVERIFY(!field<QLineEdit>(form, "mapFile")->text().isEmpty());
            QMimeData other;
            other.setText("hello");
            QDragEnterEvent refused(QPoint(5, 5), Qt::CopyAction, &other, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(form, &refused);
            QVERIFY(!refused.isAccepted());
            form->reject();
        });
    }

    void otherRouteFormats() {
        const QString kml = dir_->filePath("track.kml");
        QFile f(kml);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(samples::kGxTrackKml);
        f.close();
        addEvent([&](AddEventForm* form) {
            drop(form, {map_, kml});
            QTRY_COMPARE(field<QDateEdit>(form, "date")->date(), QDate(2020, 5, 1));
            QTRY_VERIFY(field<QComboBox>(form, "match")->isEnabled());
            QTest::keyClicks(field<QLineEdit>(form, "place"), "Doma");
            QTest::keyClicks(field<QComboBox>(form, "level"), "TR");
            field<QPushButton>(form, "create")->click();
        });
        QVERIFY(QFile::exists(database_ + "/2020_05_01 TR Doma/track.kml"));
        QVERIFY(window_->canvas()->document());
    }

    void editsTheEvent() {
        auto* edit = window_->findChild<QAction*>("editEvent");
        QVERIFY(!edit->isVisible());
        addEvent([this](AddEventForm* form) {
            drop(form, {map_, route_});
            QTRY_COMPARE(field<QLineEdit>(form, "place")->text(), QStringLiteral("Jinolice"));
            QCOMPARE(field<QLineEdit>(form, "region")->text(), QStringLiteral("Region 1"));
            QVERIFY(field<QLabel>(form, "orisLink")->isVisible());
            QTRY_COMPARE(field<QLineEdit>(form, "mapScale")->text(), QStringLiteral("10000"));  // the details have arrived
            QVERIFY(field<QLabel>(form, "orisLink")->text().contains("https://oris.ceskyorientak.cz/Zavod?id=1\">ORIS 1<"));
            field<QPushButton>(form, "create")->click();
        });
        QVERIFY(edit->isVisible());
        QTest::qWait(300);
        const auto buttons = edit->associatedObjects();
        QVERIFY(std::any_of(buttons.begin(), buttons.end(), [](QObject* o) {
            auto* b = qobject_cast<QToolButton*>(o);
            return b && b->isVisible() && !b->visibleRegion().isEmpty();
        }));
        window_->grab().save(QDir::temp().filePath("fastroute_editevent_main.png"));

        const QString json = database_ + QStringLiteral("/2026_05_02 OŽ Jinolice/event.json");
        const auto read = [&json] {
            QFile f(json);
            return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
        };
        QCOMPARE(read()["region"].toString(), QStringLiteral("Region 1"));
        // As written by an earlier version: without a region.
        QJsonObject o = read();
        o.remove("region");
        QFile f(json);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QJsonDocument(o).toJson());
        f.close();
        const auto editing = [&](const std::function<void(AddEventForm*)>& steps) {
            QTimer::singleShot(0, this, [&] {
                QTRY_VERIFY(qobject_cast<AddEventForm*>(QApplication::activeModalWidget()));
                auto* form = qobject_cast<AddEventForm*>(QApplication::activeModalWidget());
                steps(form);
                if (QTest::currentTestFailed()) form->reject();
            });
            edit->trigger();
        };
        editing([&](AddEventForm* form) {
            QCOMPARE(field<QLineEdit>(form, "mapFile")->text(), QStringLiteral("Les H21.png"));
            QCOMPARE(field<QLineEdit>(form, "routeFile")->text(), QStringLiteral("run.gpx"));
            QCOMPARE(field<QLineEdit>(form, "databaseFolder")->text(), QDir::toNativeSeparators(QFileInfo(json).absolutePath()));
            QVERIFY(field<QLineEdit>(form, "databaseFolder")->isVisible() && field<QPushButton>(form, "browseMap")->isVisible());
            QTRY_COMPARE(field<QComboBox>(form, "match")->count(), 3);
            QTRY_COMPARE(field<QLineEdit>(form, "region")->text(), QStringLiteral("Region 1"));
            QCOMPARE(field<QComboBox>(form, "match")->currentIndex(), 0);
            field<QLineEdit>(form, "place")->selectAll();
            QTest::keyClicks(field<QLineEdit>(form, "place"), "Prachov");
            form->grab().save(QDir::temp().filePath("fastroute_editevent.png"));
            field<QPushButton>(form, "create")->click();
        });
        o["region"] = "Region 1";
        o["location"] = "Prachov";
        QCOMPARE(read(), o);

        // Offline, the event keeps its ORIS id.
        qputenv("FR_ORIS_URL", "http://127.0.0.1:1/");
        editing([&](AddEventForm* form) {
            QTRY_VERIFY_WITH_TIMEOUT(field<QLabel>(form, "status")->text().contains("could not be reached"), 10000);
            QCOMPARE(field<QLineEdit>(form, "place")->text(), QStringLiteral("Prachov"));
            field<QPushButton>(form, "create")->click();
        });
        QCOMPARE(read(), o);

        // Removing the ORIS event keeps the texts.
        editing([&](AddEventForm* form) {
            auto* match = field<QComboBox>(form, "match");
            match->setCurrentIndex(match->count() - 1);
            emit match->activated(match->count() - 1);
            QCOMPARE(field<QLineEdit>(form, "place")->text(), QStringLiteral("Prachov"));
            QVERIFY(!field<QLabel>(form, "orisLink")->isVisible());
            field<QPushButton>(form, "create")->click();
        });
        o["orisId"] = QJsonValue();
        QCOMPARE(read(), o);
    }

    void changesMapAndRouteFiles() {
        addEvent([this](AddEventForm* form) {
            drop(form, {map_, route_});
            QTRY_COMPARE(field<QLineEdit>(form, "place")->text(), QStringLiteral("Jinolice"));
            QTRY_COMPARE(field<QLineEdit>(form, "mapScale")->text(), QStringLiteral("10000"));
            field<QPushButton>(form, "create")->click();
        });
        const QString folder = database_ + QStringLiteral("/2026_05_02 OŽ Jinolice/");
        // Chooses the file in Edit event and saves, answering the question if one is expected. Returns the files of the event.
        const auto change = [&](const char* button, const QString& fileName, std::optional<QMessageBox::StandardButton> answer) {
            QTimer::singleShot(0, this, [&] {
                QTRY_VERIFY(qobject_cast<AddEventForm*>(QApplication::activeModalWidget()));
                auto* form = qobject_cast<AddEventForm*>(QApplication::activeModalWidget());
                QTimer::singleShot(0, this, [&] {
                    QTRY_VERIFY(qobject_cast<QFileDialog*>(QApplication::activeModalWidget()));
                    auto* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
                    dialog->setDirectory(QFileInfo(fileName).absolutePath());
                    dialog->findChild<QLineEdit*>("fileNameEdit")->setText(QFileInfo(fileName).fileName());
                    QMetaObject::invokeMethod(dialog, "accept");
                });
                field<QPushButton>(form, button)->click();
                form->grab().save(QDir::temp().filePath("fastroute_editevent_files.png"));
                if (answer)
                    QTimer::singleShot(0, this, [&] {
                        QTRY_VERIFY(qobject_cast<QMessageBox*>(QApplication::activeModalWidget()));
                        qobject_cast<QMessageBox*>(QApplication::activeModalWidget())->button(*answer)->click();
                    });
                field<QPushButton>(form, "create")->click();
                QCOMPARE(form->isVisible(), answer == QMessageBox::No);  // refused: the window stays open
                if (form->isVisible()) form->reject();
            });
            window_->findChild<QAction*>("editEvent")->trigger();
            const database::EventInfo event = database::readEvent(folder);
            return QStringList{event.mapFile, event.routeFile};
        };
        const DocumentPtr doc = window_->canvas()->document();
        const auto session = [&] { return (*doc->sessions())[0]; };
        const auto start = [&] { return session()->adjustedRoute()->segments()[0]->waypoints()[0]->location(); };
        const auto addHandle = [&] {
            const auto h = std::make_shared<Handle>(ParameterizedLocation(0, 0), PointD(100, 50), session()->initialTransformationMatrix(), nullptr);
            session()->addHandle(h);
            session()->updateHandle(h);
        };
        addHandle();
        QCOMPARE(start().x, 100.0);

        // The same map, twice as large: the adjustment stays.
        const QString large = dir_->filePath("large.png"), wide = dir_->filePath("wide.png");
        QImage image(800, 600, QImage::Format_RGB32);
        image.fill(Qt::yellow);
        QVERIFY(image.save(large));
        QVERIFY(image.scaled(900, 300).save(wide));
        QCOMPARE(change("browseMap", large, std::nullopt), QStringList({"Les H21.png", "run.gpx"}));
        QCOMPARE(doc->map()->image().size(), QSize(800, 600));
        QCOMPARE(QImage(folder + "Les H21.png").size(), QSize(800, 600));
        QCOMPARE(QImage(folder + "Les H21 old.png").size(), QSize(400, 300));
        QVERIFY(std::abs(start().x - 200.0) < 1e-6 && std::abs(start().y - 100.0) < 1e-6);

        // Another shape: only after a question.
        change("browseMap", wide, QMessageBox::No);
        QCOMPARE(doc->map()->image().size(), QSize(800, 600));
        QCOMPARE(session()->handles().size(), size_t(1));
        change("browseMap", wide, QMessageBox::Yes);
        QCOMPARE(doc->map()->image().size(), QSize(900, 300));
        QVERIFY(session()->handles().empty());

        // The new route is where the old one was.
        addHandle();
        const QString later = dir_->filePath("later.gpx");
        QFile f(later);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(gpx().replace("T08:", "T09:"));
        f.close();
        QCOMPARE(change("browseRoute", later, QMessageBox::Yes), QStringList({"Les H21.png", "later.gpx"}));
        QVERIFY(QFile::exists(folder + "later.gpx") && QFile::exists(folder + "run.gpx"));
        QCOMPARE(session()->route()->firstWaypoint()->time().toQDateTime().toUTC().time(), QTime(9, 30));
        QCOMPARE(window_->canvas()->currentSession(), session());
        QVERIFY(std::abs(start().x - 100.0) < 1e-6 && std::abs(start().y - 50.0) < 1e-6);
        QVERIFY(window_->documentChanged());
        saveAction()->trigger();
        const DocumentPtr saved = Document::open(folder + "Les H21.qrt");
        QVERIFY(saved);
        QCOMPARE(saved->map()->image().size(), QSize(900, 300));
    }

    // The map of the open document is turned and scaled; the route and its handles stay on the same features.
    void manipulatesTheOpenMap() {
        QAction* action = window_->findChild<QAction*>("manipulateMap");
        QVERIFY(!action->isVisible());
        addEvent([this](AddEventForm* form) {
            drop(form, {map_, route_});
            QTRY_COMPARE(field<QLineEdit>(form, "place")->text(), QStringLiteral("Jinolice"));
            QTRY_COMPARE(field<QLineEdit>(form, "mapScale")->text(), QStringLiteral("10000"));
            field<QPushButton>(form, "create")->click();
        });
        QVERIFY(action->isVisible());
        const DocumentPtr doc = window_->canvas()->document();
        const SessionPtr session = (*doc->sessions())[0];
        const RoutePtr route = session->route();
        for (const auto& [pl, at] : {std::pair(route->firstPL(), PointD(100, 50)), std::pair(route->lastPL(), PointD(300, 200))}) {
            const auto h = std::make_shared<Handle>(pl, at, session->initialTransformationMatrix(), nullptr);
            session->addHandle(h);
            session->updateHandle(h);
        }
        const auto locations = [](const SessionPtr& s) {
            std::vector<PointD> list;
            for (const auto& segment : s->adjustedRoute()->segments())
                for (const auto& w : segment->waypoints()) list.push_back(w->location());
            return list;
        };
        const auto same = [](const std::vector<PointD>& a, const std::vector<PointD>& b) {
            if (a.size() != b.size()) return false;
            for (size_t i = 0; i < a.size(); i++)
                if (std::abs(a[i].x - b[i].x) > 1e-6 || std::abs(a[i].y - b[i].y) > 1e-6) return false;
            return true;
        };
        const std::vector<PointD> before = locations(session);
        std::vector<PointD> turned;  // clockwise, at half the size
        for (const PointD& p : before) turned.push_back(PointD((300 - p.y) / 2, p.x / 2));
        const auto manipulate = [&](const std::function<void(ImageManipulator*)>& steps) {
            QTimer::singleShot(0, this, [&] {
                QTRY_VERIFY(qobject_cast<ImageManipulator*>(QApplication::activeModalWidget()));
                steps(qobject_cast<ImageManipulator*>(QApplication::activeModalWidget()));
            });
            action->trigger();
        };
        const MapPtr original = doc->map();
        manipulate([](ImageManipulator* m) { m->accept(); });
        manipulate([](ImageManipulator* m) {
            m->rotateClockwise();
            m->reject();
        });
        QCOMPARE(doc->map(), original);

        manipulate([](ImageManipulator* m) {
            m->rotateClockwise();
            m->changeScale(0.5);
            m->accept();
        });
        QCOMPARE(doc->map()->image().size(), QSize(150, 200));
        QVERIFY(same(locations(session), turned));
        QVERIFY(window_->documentChanged());
        QTest::qWait(50);
        window_->grab().save(QDir::temp().filePath("fastroute_manipulated.png"));

        const auto shortcut = [this](Qt::Key key) -> QAction* {
            for (QAction* x : window_->actions())
                if (x->shortcut() == QKeySequence(Qt::CTRL | key)) return x;
            return nullptr;
        };
        QAction* undo = shortcut(Qt::Key_Z);
        QAction* redo = shortcut(Qt::Key_Y);
        QVERIFY(undo && redo);
        undo->trigger();
        QCOMPARE(doc->map(), original);
        QVERIFY(same(locations(session), before));
        redo->trigger();
        QVERIFY(same(locations(session), turned));

        // Moving a handle to where it is computes the matrices again.
        for (const auto& h : session->handles()) session->updateHandle(h);
        QVERIFY(same(locations(session), turned));

        saveAction()->trigger();
        const DocumentPtr saved = Document::open(database_ + QStringLiteral("/2026_05_02 OŽ Jinolice/Les H21.qrt"));
        QVERIFY(saved);
        QCOMPARE(saved->map()->image().size(), QSize(150, 200));
        QVERIFY(same(locations((*saved->sessions())[0]), turned));
    }

    // New: one file dialog for both files, and the first Save starts next to the map.
    void newDocumentFromFilesChosenTogether() {
        using Type = ApplicationSettings::FileDialogType;
        const QString other = dir_->filePath("other"), races = dir_->filePath("races");
        QVERIFY(QDir().mkpath(other) && QDir().mkpath(races));
        const QString map = races + "/Les H21.png", route = races + "/run.gpx";
        QVERIFY(QFile::copy(map_, map) && QFile::copy(route_, route));
        const auto native = [](const QString& f) { return QDir::toNativeSeparators(f); };
        for (const char* button : {"browseMap", "browseRoute"}) {
            settings_->initialFolders()[Type::SaveDocument] = other;
            settings_->initialFolders()[Type::ImportMapImage] = other;
            settings_->initialFolders()[Type::ImportRoute] = other;
            QTimer::singleShot(0, this, [&] {
                QTRY_VERIFY(qobject_cast<CreateNewForm*>(QApplication::activeModalWidget()));
                auto* form = qobject_cast<CreateNewForm*>(QApplication::activeModalWidget());
                QTimer::singleShot(0, this, [&] {
                    QTRY_VERIFY(qobject_cast<QFileDialog*>(QApplication::activeModalWidget()));
                    auto* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
                    dialog->setDirectory(races);
                    dialog->findChild<QLineEdit*>("fileNameEdit")->setText("\"run.gpx\" \"Les H21.png\"");
                    QMetaObject::invokeMethod(dialog, "accept");
                });
                field<QPushButton>(form, button)->click();
                form->grab().save(QDir::temp().filePath("fastroute_newdocument.png"));
                const bool chosen = form->mapImageFileName() == native(map) && form->routeFileName() == native(route);
                if (!chosen || !form->importFiles()) form->reject();
                QVERIFY(chosen);
            });
            for (QAction* a : window_->actions())
                if (a->shortcut() == QKeySequence(Qt::CTRL | Qt::Key_N)) a->trigger();
            QVERIFY(window_->canvas()->document());
            QCOMPARE(QDir(settings_->initialFolders()[Type::ImportMapImage]), QDir(races));
            QCOMPARE(QDir(settings_->initialFolders()[Type::ImportRoute]), QDir(races));

            QString folder;
            QTimer::singleShot(0, this, [&] {
                QTRY_VERIFY(qobject_cast<QFileDialog*>(QApplication::activeModalWidget()));
                auto* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
                folder = dialog->directory().absolutePath();
                QMetaObject::invokeMethod(dialog, "accept");  // with the proposed name
            });
            saveAction()->trigger();
            QCOMPARE(QDir(folder), QDir(races));
            QVERIFY(QFile::exists(races + "/Les H21.qrt"));
            QVERIFY(QFile::remove(races + "/Les H21.qrt"));
        }
    }

    // A file made with New has no event: Edit creates event.json next to the .qrt, saving that first.
    void addsAnEventToAnOpenFile() {
        const auto action = [this](const char* name) { return window_->findChild<QAction*>(QLatin1String(name)); };
        const auto whenOpen = [this](auto* type, const auto& steps) {
            using Form = std::remove_pointer_t<decltype(type)>;
            QTimer::singleShot(0, this, [steps] {
                QTRY_VERIFY(qobject_cast<Form*>(QApplication::activeModalWidget()));
                auto* form = qobject_cast<Form*>(QApplication::activeModalWidget());
                steps(form);
                if (QTest::currentTestFailed()) form->reject();
            });
        };
        whenOpen(static_cast<CreateNewForm*>(nullptr), [this](CreateNewForm* form) {
            form->setMapImageFileName(map_);
            form->setRouteFileName(route_);
            QVERIFY(form->importFiles());
        });
        for (QAction* a : window_->actions())
            if (a->shortcut() == QKeySequence(Qt::CTRL | Qt::Key_N)) a->trigger();
        QVERIFY(window_->canvas()->document());
        QVERIFY(action("editEvent")->isVisible());

        // Without details only the files change: nothing is written, and no place to save the document is asked for.
        const QString other = dir_->filePath("other/Les H21.png");
        QVERIFY(QDir().mkpath(QFileInfo(other).absolutePath()));
        QVERIFY(QImage(map_).scaled(800, 600).save(other));
        bool saved = false;
        whenOpen(static_cast<AddEventForm*>(nullptr), [&](AddEventForm* form) {
            QTRY_COMPARE(field<QLineEdit>(form, "place")->text(), QStringLiteral("Jinolice"));
            auto* match = field<QComboBox>(form, "match");
            match->setCurrentIndex(match->count() - 1);
            emit match->activated(match->count() - 1);
            QVERIFY(field<QLineEdit>(form, "place")->text().isEmpty());
            whenOpen(static_cast<QFileDialog*>(nullptr), [&](QFileDialog* dialog) {
                dialog->setDirectory(QFileInfo(other).absolutePath());
                dialog->findChild<QLineEdit*>("fileNameEdit")->setText(QFileInfo(other).fileName());
                QMetaObject::invokeMethod(dialog, "accept");
            });
            field<QPushButton>(form, "browseMap")->click();
            field<QPushButton>(form, "create")->click();
            saved = !form->isVisible();
        });
        action("editEvent")->trigger();
        QVERIFY(saved);
        QCOMPARE(window_->canvas()->document()->map()->image().size(), QSize(800, 600));
        QVERIFY(window_->canvas()->document()->fileName().isNull());
        QVERIFY(!QFile::exists(dir_->filePath("other/event.json")) && !QFile::exists(dir_->filePath("event.json")));

        const QString folder = dir_->filePath("mine");
        QVERIFY(QDir().mkpath(folder));
        const auto edit = [&](bool accept) {
            whenOpen(static_cast<AddEventForm*>(nullptr), [&, accept](AddEventForm* form) {
                QTRY_COMPARE(field<QLineEdit>(form, "place")->text(), QStringLiteral("Jinolice"));
                QTRY_COMPARE(field<QComboBox>(form, "category")->currentText(), QStringLiteral("H21"));
                QCOMPARE(field<QLineEdit>(form, "mapName")->text(), QStringLiteral("Les"));
                QCOMPARE(field<QDateEdit>(form, "date")->date(), QDate(2026, 5, 2));
                form->grab().save(QDir::temp().filePath("fastroute_describeevent.png"));
                whenOpen(static_cast<QFileDialog*>(nullptr), [folder, accept](QFileDialog* dialog) {
                    if (!accept) {
                        dialog->reject();
                        return;
                    }
                    dialog->setDirectory(folder);
                    dialog->findChild<QLineEdit*>("fileNameEdit")->setText("race.qrt");
                    QMetaObject::invokeMethod(dialog, "accept");
                });
                field<QPushButton>(form, "create")->click();
                QCOMPARE(form->isVisible(), !accept);  // cancelled: nothing typed is lost
                if (!accept) form->reject();
            });
            action("editEvent")->trigger();
        };
        edit(false);
        QVERIFY(QDir(folder).isEmpty());
        edit(true);
        QCOMPARE(QDir(folder).entryList(QDir::Files, QDir::Name), QStringList({"event.json", "race.qrt"}));
        QFile f(folder + "/event.json");
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
        QCOMPARE(o["orisId"].toString(), QStringLiteral("1"));
        QCOMPARE(o["location"].toString(), QStringLiteral("Jinolice"));
        QCOMPARE(o["date"].toString(), QStringLiteral("2026-05-02"));
        QVERIFY(QDir(database_).isEmpty());
    }

    void loadsCourseAndResult() {
        const auto reply = [](const char* data) { return "{\"Status\": \"OK\", \"Data\": " + QByteArray(data) + "}"; };
        QByteArray details = eventObject("1", "Jinolice", "50.001");
        details.replace("{\"Name\": \"H21\"}", "{\"Name\": \"H21\", \"Distance\": \"5.3\", \"Climbing\": \"180\", \"Controls\": \"17\"}");
        details.replace("1:10000", "1:10 000, E = 5m");
        server_.replies["getEvent1"] = reply(details);
        server_.replies["getEventResults"] = reply("[]");
        settings_->setOrisRegistration("ABC0001");
        const auto text = [](QWidget* form, const char* name) { return field<QLineEdit>(form, name)->text(); };
        addEvent([&](AddEventForm* form) {
            drop(form, {map_, route_});
            QTRY_COMPARE(text(form, "courseLength"), QStringLiteral("5.3"));
            QCOMPARE(text(form, "courseClimb"), QStringLiteral("180"));
            QCOMPARE(text(form, "courseControls"), QStringLiteral("17"));
            QCOMPARE(text(form, "mapScale"), QStringLiteral("10000"));
            QCOMPARE(text(form, "contourInterval"), QStringLiteral("5"));
            field<QComboBox>(form, "category")->setEditText("D21");  // ORIS has no details of this class
            QVERIFY(text(form, "courseLength").isEmpty());
            field<QComboBox>(form, "category")->setEditText("H21");
            QCOMPARE(text(form, "courseLength"), QStringLiteral("5.3"));
            // The list shows names, the field gets the code.
            auto* discipline = field<QComboBox>(form, "discipline");
            const int night = discipline->findData("NO");
            QVERIFY(discipline->itemText(night).contains("NO") && discipline->itemText(night) != "NO");
            discipline->setCurrentIndex(night);
            emit discipline->activated(night);
            QCOMPARE(discipline->currentText(), QStringLiteral("NO"));
            QVERIFY(field<QCheckBox>(form, "night")->isChecked());
            field<QPushButton>(form, "create")->click();
        });
        const QString json = database_ + QStringLiteral("/2026_05_02 OŽ Jinolice/event.json");
        const auto read = [&json] {
            QFile f(json);
            return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
        };
        QCOMPARE(read()["course"].toObject()["controls"].toInt(), 17);
        QVERIFY(read()["result"].isNull() && read()["night"].toBool());

        // The results are published later.
        QTimer::singleShot(0, this, [&] {
            QTRY_VERIFY(qobject_cast<AddEventForm*>(QApplication::activeModalWidget()));
            auto* form = qobject_cast<AddEventForm*>(QApplication::activeModalWidget());
            auto* status = field<QLabel>(form, "status");
            QTRY_VERIFY(status->text().isEmpty());
            QTest::qWait(300);
            field<QPushButton>(form, "refresh")->click();
            QTRY_VERIFY(status->text().contains("not in the results"));
            server_.replies["getEventResults"] =
                reply("{\"Result_1\": {\"ClassDesc\": \"H21\", \"Place\": \"3.\", \"RegNo\": \"ABC0001\", \"Time\": \"51:07\", \"Loss\": \"+ 4:01\"}}");
            field<QPushButton>(form, "refresh")->click();
            QTRY_COMPARE(text(form, "resultTime"), QStringLiteral("51:07"));
            QCOMPARE(text(form, "resultPlace"), QStringLiteral("3"));
            QVERIFY(status->text().isEmpty());
            field<QLineEdit>(form, "resultsUrl")->setText("example.org/r");
            form->grab().save(QDir::temp().filePath("fastroute_editevent_v2.png"));
            field<QPushButton>(form, "create")->click();
        });
        window_->findChild<QAction*>("editEvent")->trigger();
        QCOMPARE(read()["result"].toObject()["timeS"].toInt(), 3067);
        QCOMPARE(read()["result"].toObject()["lossS"].toInt(), 241);
        QCOMPARE(read()["resultsUrl"].toString(), QStringLiteral("http://example.org/r"));
        QVERIFY(read()["night"].toBool());
        for (const QString& r : server_.requests) QVERIFY(!r.contains("ABC0001"));
        bool shown = false;
        QTimer::singleShot(0, this, [&] {
            QTRY_VERIFY(qobject_cast<AddEventForm*>(QApplication::activeModalWidget()));
            auto* form = qobject_cast<AddEventForm*>(QApplication::activeModalWidget());
            auto* results = field<QLabel>(form, "resultsLink");
            shown = results->isVisible() && results->text().contains("href=\"http://example.org/r\"") && text(form, "resultTime") == "51:07" &&
                    text(form, "courseControls") == "17";
            form->reject();
        });
        window_->findChild<QAction*>("editEvent")->trigger();
        QVERIFY(shown);
    }

    void linksToTheSplits() {
        QByteArray details = "{\"Status\": \"OK\", \"Data\": " + eventObject("1", "Jinolice", "50.001") + "}";
        details.replace("{\"Name\": \"H21\"}", "{\"ID\": \"11\", \"Name\": \"H21\"}").replace("{\"Name\": \"D21\"}", "{\"ID\": \"12\", \"Name\": \"D21\"}");
        server_.replies["getEvent1"] = details;
        const QString splits = QStringLiteral("https://oris.ceskyorientak.cz/Mezicasy?compid=1&classid=%1");
        const auto link = [](QWidget* form) { return field<QLineEdit>(form, "resultsUrl"); };
        const auto setCategory = [](QWidget* form, const char* name) { field<QComboBox>(form, "category")->setEditText(name); };
        const auto saved = [this] {
            QFile f(database_ + QStringLiteral("/2026_05_02 OŽ Jinolice/event.json"));
            return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object()["resultsUrl"].toString() : QString();
        };
        const auto edit = [this](const std::function<void(AddEventForm*)>& steps) {
            bool done = false;
            QTimer::singleShot(0, this, [&] {
                QTRY_VERIFY(qobject_cast<AddEventForm*>(QApplication::activeModalWidget()));
                auto* form = qobject_cast<AddEventForm*>(QApplication::activeModalWidget());
                QTRY_COMPARE(field<QComboBox>(form, "category")->count(), 2);  // the event is loaded
                steps(form);
                field<QPushButton>(form, "create")->click();
                done = true;
            });
            window_->findChild<QAction*>("editEvent")->trigger();
            QVERIFY(done);
        };
        addEvent([&](AddEventForm* form) {
            drop(form, {map_, route_});
            QTRY_COMPARE(link(form)->text(), splits.arg(11));
            setCategory(form, "D21");
            QCOMPARE(link(form)->text(), splits.arg(12));
            setCategory(form, "X");
            QVERIFY(link(form)->text().isEmpty());
            setCategory(form, "H21");
            field<QPushButton>(form, "create")->click();
        });
        QCOMPARE(saved(), splits.arg(11));
        edit([&](AddEventForm* form) {  // follows the category
            QCOMPARE(link(form)->text(), splits.arg(11));
            setCategory(form, "D21");
        });
        QCOMPARE(saved(), splits.arg(12));
        edit([&](AddEventForm* form) {  // a typed link stays
            link(form)->selectAll();
            QTest::keyClicks(link(form), "https://example.org/r");
            setCategory(form, "H21");
        });
        QCOMPARE(saved(), QStringLiteral("https://example.org/r"));
        edit([&](AddEventForm* form) { setCategory(form, "D21"); });
        QCOMPARE(saved(), QStringLiteral("https://example.org/r"));
    }

    void lateRepliesKeepTypedText() {
        server_.holdDetails = true;
        addEvent([this](AddEventForm* form) {
            drop(form, {map_, route_});
            QTRY_COMPARE(field<QLineEdit>(form, "place")->text(), QStringLiteral("Jinolice"));
            auto* mapName = field<QLineEdit>(form, "mapName");
            mapName->selectAll();
            QTest::keyClicks(mapName, "Mine");
            QTRY_VERIFY(!server_.held.empty());
            server_.release();
            QTRY_COMPARE(field<QComboBox>(form, "category")->count(), 2);
            QCOMPARE(mapName->text(), QStringLiteral("Mine"));
            QCOMPARE(field<QComboBox>(form, "category")->currentText(), QStringLiteral("H21"));
            form->reject();
        });
        QVERIFY(QDir(database_).isEmpty());
        QVERIFY(!window_->canvas()->document());
    }

    void worksWithoutOris() {
        qputenv("FR_ORIS_URL", "http://127.0.0.1:1/");
        addEvent([this](AddEventForm* form) {
            drop(form, {map_, route_});
            QTRY_VERIFY_WITH_TIMEOUT(field<QLabel>(form, "status")->text().contains("could not be reached"), 10000);
            QVERIFY(!field<QPushButton>(form, "create")->isEnabled());
            QTest::keyClicks(field<QLineEdit>(form, "place"), "Doma");
            QTest::keyClicks(field<QComboBox>(form, "level"), "TR");
            QCOMPARE(field<QLineEdit>(form, "mapName")->text(), QStringLiteral("Les H21"));
            QVERIFY(field<QPushButton>(form, "create")->isEnabled());
            field<QPushButton>(form, "create")->click();
        });
        QVERIFY(QFile::exists(database_ + "/2026_05_02 TR Doma/Les H21.png"));
        QVERIFY(window_->canvas()->document());
    }

    void liveOris() {
        const QDir data(QStringLiteral(FR_TESTDATA_DIR) + "/../Test_data");
        if (!qEnvironmentVariableIsSet("FR_ORIS_LIVE") || !data.exists("Slatina NOPB.jpg")) QSKIP("live test not requested");
        qunsetenv("FR_ORIS_URL");
        addEvent([&](AddEventForm* form) {
            drop(form, {data.filePath("Slatina NOPB.jpg"), data.filePath("Afternoon_Run.gpx")});
            QTRY_VERIFY_WITH_TIMEOUT(!field<QLineEdit>(form, "place")->text().isEmpty(), 20000);
            QTRY_VERIFY_WITH_TIMEOUT(field<QComboBox>(form, "category")->count() > 0, 20000);
            for (const char* n : {"name", "place", "organiser", "mapName"}) qInfo() << n << field<QLineEdit>(form, n)->text();
            qInfo() << field<QComboBox>(form, "match")->currentText() << field<QComboBox>(form, "category")->currentText();
            form->grab().save(QDir::temp().filePath("fastroute_addevent_live.png"));
            field<QPushButton>(form, "create")->click();
        });
        QDirIterator it(database_, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) qInfo() << it.next();
        QVERIFY(window_->canvas()->document());
        QTest::qWait(500);
        window_->grab().save(QDir::temp().filePath("fastroute_addevent_main.png"));
    }
};

QTEST_MAIN(UiAddEventTests)
#include "test_ui_addevent.moc"
