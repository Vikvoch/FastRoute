// The update window at startup and the help menu of the real main window, with a local server in place of GitHub.
#include <QtTest>

#include <QDialog>
#include <QMenu>
#include <QPushButton>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QToolButton>

#include <algorithm>

#include "core/ApplicationSettings.h"
#include "ui/MainWindow.h"

using namespace fr;
using namespace fr::ui;

class UiUpdateTests : public QObject {
    Q_OBJECT
    QTcpServer server_;
    int requests_ = 0;

    // Starts the app and presses the button of the update window. False if no window opened.
    static bool startAndPress(const ApplicationSettingsPtr& settings, const QString& button) {
        MainWindow window(settings);
        window.show();
        window.checkForUpdatesAtStartup();
        bool shown = false;
        QTimer poll;
        connect(&poll, &QTimer::timeout, &window, [&] {
            auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if (!dialog) return;
            for (auto* b : dialog->findChildren<QPushButton*>())
                if (b->text() == button) {
                    shown = dialog->windowTitle() == "New version available";
                    b->click();
                    return;
                }
        });
        poll.start(50);
        (void)QTest::qWaitFor([&] { return shown; }, 3000);
        return shown;
    }

private slots:
    void initTestCase() {
        QCoreApplication::setApplicationName("FastRouteTest");
        QCoreApplication::setApplicationVersion("1.0.0");
        QStandardPaths::setTestModeEnabled(true);  // never touch the user's real settings
        QVERIFY(server_.listen(QHostAddress::LocalHost));
        qputenv("FR_UPDATE_URL", QStringLiteral("http://127.0.0.1:%1/").arg(server_.serverPort()).toLatin1());
        connect(&server_, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket* s = server_.nextPendingConnection()) {
                connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
                connect(s, &QTcpSocket::readyRead, s, [this, s] {
                    s->readAll();
                    requests_++;
                    const QByteArray body = "{\"tag_name\": \"v1.1.0\", \"html_url\": \"https://example.com/\", \"body\": \"- New: faster\", \"assets\": []}";
                    s->write("HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body);
                    s->disconnectFromHost();
                });
            }
        });
    }

    void offersTheUpdateAtEveryStart() {
        auto settings = std::make_shared<ApplicationSettings>();
        QVERIFY(startAndPress(settings, "Close"));
        QVERIFY(startAndPress(settings, "Skip this version"));
        QCOMPARE(requests_, 2);
        QVERIFY(!startAndPress(settings, "Close"));  // skipped
        QCOMPARE(requests_, 3);
        settings->setCheckForUpdates(false);
        QVERIFY(!startAndPress(settings, "Close"));
        QCOMPARE(requests_, 3);
    }

    void helpMenu() {
        MainWindow window(std::make_shared<ApplicationSettings>());
        const auto texts = [&](const char* button) {
            QStringList result;
            for (const QAction* a : window.findChild<QToolButton*>(QLatin1String(button))->menu()->actions())
                if (!a->isSeparator()) result << a->text().remove('&');
            return result;
        };
        QCOMPARE(texts("helpButton"), QStringList({"User guide", "What's new", "Report a problem", "Check for updates...", "About..."}));
        QCOMPARE(texts("settingsButton"), QStringList({"Language...", "Event database...", "Exit"}));
    }
};

QTEST_MAIN(UiUpdateTests)
#include "test_ui_update.moc"
