// Uploading an event from the real main window, with a local server in place of the website.
// With FR_DATABASE_LIVE=<token>, FR_DATABASE_ADDRESS and testdata/ present, liveUpload() pushes a real event.
#include <QtTest>

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>

#include <functional>

#include "core/ApplicationSettings.h"
#include "core/Document.h"
#include "core/EventDatabase.h"
#include "core/Lap.h"
#include "core/LapCollection.h"
#include "core/exporters/GpxExporter.h"
#include "core/Map.h"
#include "core/Route.h"
#include "core/RouteSegment.h"
#include "core/Session.h"
#include "core/Waypoint.h"
#include "core/DocumentSettings.h"
#include "ui/DatabaseClient.h"
#include "ui/MainWindow.h"
#include "ui/Theme.h"
#include "ui/dialogs/DatabaseSettingsForm.h"
#include "core/actions/CutRouteAction.h"
#include "ui/dialogs/CreateNewForm.h"
#include "ui/dialogs/AddEventForm.h"
#include "ui/dialogs/RouteCutForm.h"
#include "ui/dialogs/UploadEventForm.h"
#include "ui/widgets/Canvas.h"

using namespace fr;
using namespace fr::ui;

namespace {

struct Request {
    QByteArray method, path, authorization, body;
};

class FakeWebsite : public QTcpServer {
public:
    std::vector<Request> requests;
    // "status body", empty to break the connection, or "wait" for no answer.
    std::function<QByteArray(const Request&)> answer;

    FakeWebsite() {
        connect(this, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket* s = nextPendingConnection()) {
                connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
                auto data = std::make_shared<QByteArray>();
                connect(s, &QTcpSocket::readyRead, s, [this, s, data] {
                    *data += s->readAll();
                    const qsizetype end = data->indexOf("\r\n\r\n");
                    if (end < 0) return;
                    qsizetype length = 0;
                    Request r;
                    const QList<QByteArray> head = data->left(end).split('\n');
                    r.method = head[0].split(' ').value(0);
                    r.path = head[0].split(' ').value(1);
                    for (const QByteArray& line : head) {
                        const QByteArray name = line.left(line.indexOf(':')).toLower(), value = line.mid(line.indexOf(':') + 1).trimmed();
                        if (name == "content-length") length = value.toLongLong();
                        if (name == "authorization") r.authorization = value;
                    }
                    if (data->size() < end + 4 + length) return;
                    r.body = data->mid(end + 4, length);
                    data->clear();
                    requests.push_back(r);
                    const QByteArray a = answer(r);
                    if (a == "wait") return;
                    if (a.isEmpty()) {
                        s->abort();
                        return;
                    }
                    const QByteArray body = a.mid(4);
                    s->write("HTTP/1.1 " + a.left(3) + " X\r\nConnection: close\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body);
                    s->disconnectFromHost();
                });
            }
        });
    }
};

template <typename T>
T* field(QWidget* w, const char* name) { return w->findChild<T*>(QLatin1String(name)); }

}  // namespace

class UiUploadTests : public QObject {
    Q_OBJECT
    FakeWebsite server_;
    std::unique_ptr<QTemporaryDir> dir_;
    ApplicationSettingsPtr settings_;
    std::unique_ptr<MainWindow> window_;
    QString document_;

    QString address() const { return QStringLiteral("http://127.0.0.1:%1").arg(server_.serverPort()); }
    template <typename Form>
    void whenOpen(const std::function<void(Form*)>& steps) {
        QTimer::singleShot(0, this, [steps] {
            QTRY_VERIFY(qobject_cast<Form*>(QApplication::activeModalWidget()));
            auto* form = qobject_cast<Form*>(QApplication::activeModalWidget());
            steps(form);
            if (QTest::currentTestFailed()) form->reject();
        });
    }
    void upload(const std::function<void(UploadEventForm*)>& steps) {
        bool ran = false;
        whenOpen<UploadEventForm>([&](UploadEventForm* form) {
            ran = true;
            steps(form);
        });
        window_->findChild<QAction*>("uploadEvent")->trigger();
        QVERIFY(ran);
    }
    QStringList paths() const {
        QStringList r;
        for (const Request& q : server_.requests) r << QString::fromLatin1(q.method + ' ' + q.path);
        return r;
    }

private slots:
    void initTestCase() {
        QStandardPaths::setTestModeEnabled(true);  // never touch the user's real settings
        theme::apply(*qApp);
        QVERIFY(server_.listen(QHostAddress::LocalHost));
    }

    void init() {
        server_.requests.clear();
        server_.answer = [](const Request& r) -> QByteArray {
            if (r.path.endsWith("/check")) return "200 {\"ok\":true}";
            if (r.path.endsWith("/uploads")) return "201 {\"uploadId\":\"u1\"}";
            if (r.path.endsWith("/commit")) return "200 {\"eventId\":\"e\"}";
            return "204 ";
        };
        dir_ = std::make_unique<QTemporaryDir>();
        database::EventInfo event;
        event.date = QDate(2026, 5, 2);
        event.name = "Race <b>";
        event.mapFile = "Les H21.png";
        database::writeEvent(dir_->path(), event);
        auto segment = std::make_shared<RouteSegment>();
        const DateTime start(2026, 5, 2, 8, 30, 0, 0, DateTimeKind::Utc);
        for (int i = 0; i < 30; i++)
            segment->waypoints().push_back(std::make_shared<Waypoint>(start.addSeconds(i * 10), LongLat(16.0 + i * 0.0002, 50.0 + i * i * 0.00001), std::nullopt, std::nullopt, std::nullopt));
        auto laps = std::make_shared<LapCollection>();
        laps->add(std::make_shared<Lap>(start, LapType::Start));
        laps->add(std::make_shared<Lap>(start.addSeconds(290), LapType::Stop));
        QImage image(400, 300, QImage::Format_RGB32);
        image.fill(Qt::yellow);
        Document doc(std::make_shared<Map>(image), std::make_shared<Route>(std::vector<RouteSegmentPtr>{segment}), laps, std::make_shared<DocumentSettings>());
        document_ = dir_->filePath("Les H21.qrt");
        doc.save(document_);

        settings_ = std::make_shared<ApplicationSettings>();
        settings_->setDatabaseUrl(address());
        settings_->setDatabaseToken("obdb_test");
        window_ = std::make_unique<MainWindow>(settings_);
        window_->resize(1200, 800);
        window_->show();
        QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
        window_->openDocumentWithFileName(document_, false);
        QVERIFY(window_->canvas()->document());
    }
    void cleanup() {
        if (window_) window_->setDocumentChangedForTest(false);
        window_.reset();
    }

    void uploadsInThreeSteps() {
        QVERIFY(window_->findChild<QAction*>("uploadEvent")->isVisible());
        int breaks = 1;
        server_.answer = [answer = server_.answer, &breaks](const Request& r) {
            if (r.path.endsWith("/display") && breaks-- > 0) return QByteArray();  // the connection breaks once
            return answer(r);
        };
        upload([this](UploadEventForm* form) {
            field<QCheckBox>(form, "overwrite")->setChecked(true);
            field<QPushButton>(form, "upload")->click();
            QTRY_VERIFY_WITH_TIMEOUT(field<QLabel>(form, "status")->text().contains("/events/"), 15000);
            form->grab().save(QDir::temp().filePath("fastroute_upload.png"));
            QVERIFY(!field<QPushButton>(form, "upload")->isEnabled());
            form->reject();
        });
        QCOMPARE(paths(), QStringList({"POST /api/v1/uploads", "PUT /api/v1/uploads/u1/files/map", "PUT /api/v1/uploads/u1/files/display",
                                       "PUT /api/v1/uploads/u1/files/display", "PUT /api/v1/uploads/u1/files/thumb", "PUT /api/v1/uploads/u1/files/gpx",
                                       "PUT /api/v1/uploads/u1/files/route", "POST /api/v1/uploads/u1/commit"}));
        for (const Request& r : server_.requests) QCOMPARE(r.authorization, QByteArray("Bearer obdb_test"));
        const QJsonObject manifest = QJsonDocument::fromJson(server_.requests[0].body).object();
        QVERIFY(manifest["overwriteDetails"].toBool());
        QCOMPARE(manifest["details"].toObject()["name"].toString(), QStringLiteral("Race <b>"));
        QCOMPARE(manifest["eventId"].toString(), database::readEvent(dir_->path()).uuid);
        QCOMPARE(manifest["files"].toArray()[1].toObject()["size"].toInteger(), server_.requests[3].body.size());

        // Again: the same event.
        server_.requests.clear();
        upload([](UploadEventForm* form) {
            field<QPushButton>(form, "upload")->click();
            QTRY_VERIFY_WITH_TIMEOUT(field<QLabel>(form, "status")->text().contains("/events/"), 15000);
            form->reject();
        });
        const QJsonObject again = QJsonDocument::fromJson(server_.requests[0].body).object();
        QCOMPARE(again["eventId"], manifest["eventId"]);
        QVERIFY(!again["overwriteDetails"].toBool());
    }

    void uploadsSeveralMaps() {
        const auto trigger = [this](const char* action) { window_->findChild<QAction*>(QLatin1String(action))->trigger(); };
        QStringList started;
        window_->startInstance = [&](const QStringList& args) {
            started << args;
            return true;
        };
        QTemporaryDir elsewhere;
        QImage image(500, 350, QImage::Format_RGB32);
        image.fill(Qt::green);
        QVERIFY(image.save(elsewhere.filePath("scan.png")));
        QVERIFY(QFile::copy(elsewhere.filePath("scan.png"), elsewhere.filePath("wrong.png")));
        whenOpen<AddEventForm>([&](AddEventForm* form) {
            QVERIFY(!field<QPushButton>(form, "remove2"));
            form->linkMaps({elsewhere.filePath("wrong.png"), elsewhere.filePath("scan.png")});
            QVERIFY(field<QPushButton>(form, "remove2")->isVisible() && !field<QPushButton>(form, "remove1"));
            field<QPushButton>(form, "remove2")->click();
            QVERIFY(database::readEvent(dir_->path()).maps.empty());  // nothing until Save
            field<QPushButton>(form, "create")->click();
        });
        trigger("editEvent");
        QCOMPARE(database::readEvent(dir_->path()).maps.size(), size_t(2));
        const database::EventMap added = database::readEvent(dir_->path()).maps.at(1);
        QVERIFY(QFile::exists(dir_->filePath(added.mapFile)));
        // The image opens in another FastRoute, also later from the list.
        const QStringList other{"/map", QDir::toNativeSeparators(dir_->filePath(added.document))};
        QCOMPARE(started, other);
        whenOpen<AddEventForm>([&](AddEventForm* form) {
            QVERIFY(!field<QPushButton>(form, "open1"));  // this window
            field<QPushButton>(form, "open2")->click();
            QCoreApplication::processEvents();
            form->grab().save(QDir::temp().filePath("fastroute_eventmaps.png"));
            form->reject();
        });
        trigger("editEvent");
        QCOMPARE(started, other + other);

        const auto refused = [&] {
            QString message;
            whenOpen<QMessageBox>([&](QMessageBox* box) {
                message = box->text();
                box->accept();
            });
            trigger("uploadEvent");
            return message;
        };
        // The cut tool, with its window.
        const auto cut = [&](int seconds, CutType type) {
            const SessionPtr session = window_->canvas()->currentSession();
            const DateTime time(2026, 5, 2, 8, 30 + seconds / 60, seconds % 60, 0, DateTimeKind::Utc);
            whenOpen<RouteCutForm>([type](RouteCutForm* form) {
                form->setCutType(type);
                form->accept();
            });
            window_->canvas()->cut(*session->route()->getParameterizedLocationFromTime(time), time);
        };
        QVERIFY(refused().contains("Map 2 is not saved yet"));
        QFile gpx(elsewhere.filePath("run.gpx"));
        QVERIFY(gpx.open(QIODevice::WriteOnly));
        exporters::GpxExporter(window_->canvas()->currentSession(), &gpx).exportGpx();
        gpx.close();
        cut(120, CutType::After);
        window_->canvas()->document()->save(document_);
        window_->setDocumentChangedForTest(false);

        // What the other FastRoute does; it uploads both maps. The event has no recorded file and the first map is cut, so it asks for the route.
        window_ = std::make_unique<MainWindow>(settings_);
        window_->resize(1200, 800);
        window_->show();
        QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
        whenOpen<CreateNewForm>([&](CreateNewForm* form) {
            QVERIFY(form->mapImageFileName().contains(QFileInfo(added.mapFile).fileName()));
            QTRY_VERIFY(!form->transformedImage().isNull());
            form->setRouteFileName(gpx.fileName());
            form->importFiles();
        });
        window_->handleCommandLine(other);
        QCOMPARE(window_->canvas()->document()->map()->image().size(), QSize(500, 350));
        QVERIFY(window_->windowTitle().startsWith(added.document));
        QTest::qWait(100);
        window_->grab().save(QDir::temp().filePath("fastroute_secondmap.png"));
        // No button is cut off, although the window is narrow.
        for (const char* bar : {"toolStrip", "segmented", "viewBar"})
            for (QToolButton* b : field<QToolBar>(window_.get(), bar)->findChildren<QToolButton*>(Qt::FindDirectChildrenOnly))
                if (b->defaultAction() && b->defaultAction()->isVisible()) QVERIFY2(b->isVisible(), qPrintable(b->defaultAction()->objectName()));
        cut(120, CutType::Before);
        for (QAction* a : window_->actions())
            if (a->shortcut() == QKeySequence(Qt::CTRL | Qt::Key_S)) a->trigger();
        QVERIFY(QFile::exists(dir_->filePath(added.document)));

        server_.requests.clear();
        upload([this](UploadEventForm* form) {
            QCOMPARE(field<QLabel>(form, "maps")->text(), QStringLiteral("Maps: 2"));
            field<QPushButton>(form, "upload")->click();
            QTRY_VERIFY_WITH_TIMEOUT(field<QLabel>(form, "status")->text().contains("/events/"), 15000);
            form->reject();
        });
        const QString files = "PUT /api/v1/uploads/u1/files/";
        QCOMPARE(paths(), QStringList({"POST /api/v1/uploads", files + "map", files + "display", files + "thumb", files + "gpx", files + "route", files + "map?map=1",
                                       files + "display?map=1", files + "route?map=1", "POST /api/v1/uploads/u1/commit"}));
        const QJsonObject manifest = QJsonDocument::fromJson(server_.requests[0].body).object();
        QCOMPARE(manifest["georef"].toObject()["width"].toInt(), 400);  // the first map, although the second is open
        QCOMPARE(manifest["extraMaps"].toArray()[0].toObject()["georef"].toObject()["width"].toInt(), 500);
        QCOMPARE(manifest["stats"].toObject()["durationS"].toInt(), 290);  // the whole run
        window_->handleCommandLine({"/map", document_});  // a saved one is just opened
        QCOMPARE(window_->canvas()->document()->map()->image().size(), QSize(400, 300));

        // Removing keeps the files.
        whenOpen<AddEventForm>([&](AddEventForm* form) {
            field<QPushButton>(form, "remove2")->click();
            field<QPushButton>(form, "create")->click();
        });
        trigger("editEvent");
        QVERIFY(database::readEvent(dir_->path()).maps.empty() && QFile::exists(dir_->filePath(added.document)));
    }

    void asksBeforeReplacingTheEventsMap() {
        // Another document in the event's folder, as people kept them for a map exchange.
        QVERIFY(QFile::copy(document_, dir_->filePath("Second.qrt")));
        const auto answer = [this](const QString& button) {
            whenOpen<QMessageBox>([button](QMessageBox* box) {
                for (QAbstractButton* b : box->buttons())
                    if (b->text() == button) return b->click();
                QFAIL("no such button");
            });
        };
        QVERIFY(window_->openDocumentWithFileName(dir_->filePath("Second.qrt"), false));
        answer("Cancel");
        window_->findChild<QAction*>("uploadEvent")->trigger();
        QVERIFY(server_.requests.empty() && database::readEvent(dir_->path()).maps.empty());

        QString message;
        whenOpen<QMessageBox>([&, this](QMessageBox* box) {
            whenOpen<QMessageBox>([&message](QMessageBox* error) {
                message = error->text();
                error->accept();
            });
            for (QAbstractButton* b : box->buttons())
                if (b->text() == "Add to the event") return b->click();
        });
        window_->findChild<QAction*>("uploadEvent")->trigger();
        QVERIFY2(message.contains("Cut the route"), qPrintable(message));  // both have the whole route
        const auto maps = database::readEvent(dir_->path()).maps;
        QCOMPARE(maps.size(), size_t(2));
        QCOMPARE(maps[0].document, QStringLiteral("Les H21.qrt"));
        QCOMPARE(maps[1].document, QStringLiteral("Second.qrt"));

        // The first map's document needs no question.
        database::removeMap(dir_->path(), 1);
        QVERIFY(window_->openDocumentWithFileName(document_, false));
        upload([](UploadEventForm* form) {
            QVERIFY(!field<QLabel>(form, "maps"));
            form->reject();
        });
    }

    void reportsErrorsAndTriesAgain() {
        QByteArray refusal = "401 {\"error\":\"unauthorized\"}";
        server_.answer = [answer = server_.answer, &refusal](const Request& r) { return refusal.isEmpty() ? answer(r) : refusal; };
        upload([&](UploadEventForm* form) {
            auto* status = field<QLabel>(form, "status");
            auto* button = field<QPushButton>(form, "upload");
            button->click();
            QTRY_VERIFY(status->text().contains("does not accept the token"));
            QCOMPARE(server_.requests.size(), size_t(1));  // not repeated
            refusal = "507 {\"error\":\"storage_full\"}";
            button->click();
            QTRY_VERIFY(status->text().contains("storage is full"));
            refusal = "400 {\"error\":\"invalid_request\",\"details\":[\"<i>name\"]}";
            button->click();
            QTRY_VERIFY(status->text().contains("invalid_request") && status->text().contains("&lt;i&gt;"));
            refusal = "302 ";
            button->click();
            QTRY_VERIFY(status->text().contains("no event database at this address"));
            refusal.clear();
            button->click();
            QTRY_VERIFY_WITH_TIMEOUT(status->text().contains("/events/"), 15000);
            form->reject();
        });
    }

    void closingStopsTheUpload() {
        upload([this](UploadEventForm* form) {
            server_.answer = [answer = server_.answer, form](const Request& r) {
                if (r.path.endsWith("/files/map")) QTimer::singleShot(0, form, &QDialog::reject);
                return r.path.endsWith("/files/map") ? QByteArray("wait") : answer(r);
            };
            field<QPushButton>(form, "upload")->click();
            QTRY_VERIFY(!form->isVisible());
        });
        QTest::qWait(2500);  // longer than the pause before another attempt
        QCOMPARE(paths().last(), QStringLiteral("PUT /api/v1/uploads/u1/files/map"));
        QCOMPARE(paths().size(), 2);
    }

    void asksForTheSettingsFirst() {
        settings_->setDatabaseToken("");
        settings_->setDatabaseUrl("");
        bool uploading = false;
        whenOpen<DatabaseSettingsForm>([&](DatabaseSettingsForm* form) {
            auto* status = field<QLabel>(form, "status");
            field<QLineEdit>(form, "registration")->setText(" abc 0123");
            field<QLineEdit>(form, "address")->setText("http://example.org");
            field<QPushButton>(form, "save")->click();
            QVERIFY(form->isVisible() && status->text().contains("https://"));
            field<QLineEdit>(form, "address")->setText(address() + "/settings");
            field<QLineEdit>(form, "token")->setText("obdb_new ");
            field<QPushButton>(form, "test")->click();
            QTRY_VERIFY(status->text().contains("work"));
            QCOMPARE(server_.requests.back().authorization, QByteArray("Bearer obdb_new"));
            form->grab().save(QDir::temp().filePath("fastroute_databasesettings.png"));
            whenOpen<UploadEventForm>([&uploading](UploadEventForm* next) {
                uploading = true;
                next->reject();
            });
            field<QPushButton>(form, "save")->click();
        });
        window_->findChild<QAction*>("uploadEvent")->trigger();
        QVERIFY(uploading);
        QCOMPARE(settings_->databaseUrl(), address());
        QCOMPARE(settings_->databaseToken(), QStringLiteral("obdb_new"));
        QCOMPARE(settings_->orisRegistration(), QStringLiteral("ABC0123"));
    }

    void addresses() {
        QCOMPARE(DatabaseClient::siteUrl(" ob.example.dev/list?x=1 ").toString(), QStringLiteral("https://ob.example.dev"));
        QCOMPARE(DatabaseClient::siteUrl("http://localhost:8787/").toString(), QStringLiteral("http://localhost:8787"));
        QVERIFY(!DatabaseClient::siteUrl("http://ob.example.dev").isValid() && !DatabaseClient::siteUrl("").isValid() && !DatabaseClient::siteUrl("ftp://x.cz").isValid());
        QCOMPARE(DatabaseClient::eventUrl("https://a.cz", "id").toString(), QStringLiteral("https://a.cz/events/id"));
    }

    void liveUpload() {
        const QString token = qEnvironmentVariable("FR_DATABASE_LIVE");
        QDirIterator it(QStringLiteral(FR_TESTDATA_DIR) + "/Race_data", {"*.qrt"}, QDir::Files, QDirIterator::Subdirectories);
        if (token.isEmpty() || !it.hasNext()) QSKIP("live test not requested");
        const QFileInfo source(it.next());
        // A copy: uploading writes the uuid into event.json.
        QTemporaryDir copy;
        for (const QFileInfo& f : source.dir().entryInfoList(QDir::Files)) QVERIFY(QFile::copy(f.filePath(), copy.filePath(f.fileName())));
        settings_->setDatabaseUrl(qEnvironmentVariable("FR_DATABASE_ADDRESS", "http://localhost:8787"));
        settings_->setDatabaseToken(token);
        window_->openDocumentWithFileName(copy.filePath(source.fileName()), false);
        QElapsedTimer timer;
        timer.start();
        const auto send = [](UploadEventForm* form) {
            field<QPushButton>(form, "upload")->click();
            QTRY_VERIFY_WITH_TIMEOUT(field<QPushButton>(form, "upload")->isEnabled() || field<QLabel>(form, "status")->text().contains("/events/"), 60000);
            qInfo() << field<QLabel>(form, "status")->text();
            QVERIFY(field<QLabel>(form, "status")->text().contains("/events/"));
            form->reject();
        };
        upload(send);
        // Again with the same document as a second map, cut half way.
        const QString second = copy.filePath("second.qrt");
        QVERIFY(QFile::copy(source.filePath(), second));
        database::addMap(copy.path(), source.fileName(), second);
        const auto cut = [](const DocumentPtr& doc, CutType type) {
            const SessionPtr session = (*doc->sessions())[0];
            const DateTime start = session->route()->firstWaypoint()->time();
            const DateTime half = start.addSeconds(session->route()->lastWaypoint()->time().subtract(start).totalSeconds() / 2);
            actions::CutRouteAction(session, half, type).execute();
        };
        const DocumentPtr other = Document::open(second, std::make_shared<DocumentSettings>());
        cut(other, CutType::Before);
        other->save(second);
        cut(window_->canvas()->document(), CutType::After);
        upload(send);
        qInfo() << timer.elapsed() << "ms";
        window_->grab().save(QDir::temp().filePath("fastroute_upload_live_main.png"));
    }
};

QTEST_MAIN(UiUploadTests)
#include "test_ui_upload.moc"
