// Tests of the update check's release parsing (core/UpdateInfo).
#include <QtTest>

#include "core/UpdateInfo.h"

using namespace fr::update;

class TestUpdate : public QObject {
    Q_OBJECT
private:
    static QByteArray release(const QString& tag) {
        // No multi-line raw string: moc (Qt 6.8) fails to parse them in a file with a Q_OBJECT class.
        return QStringLiteral(
                   "{\"tag_name\": \"%1\", \"html_url\": \"https://github.com/Vikvoch/FastRoute/releases/tag/%1\","
                   " \"body\": \"* Faster map loading\", \"assets\": ["
                   " {\"name\": \"FastRoute-1.2.0-windows-portable.zip\", \"browser_download_url\": \"https://example.com/p.zip\"},"
                   " {\"name\": \"FastRoute-1.2.0-windows-Setup.exe\", \"browser_download_url\": \"https://example.com/s.exe\"}]}")
            .arg(tag)
            .toUtf8();
    }

private slots:
    void parsesRelease() {
        const auto r = parseRelease(release("v1.2.0"), QStringLiteral("-windows-Setup.exe"));
        QVERIFY(r.has_value());
        QCOMPARE(r->versionText, QStringLiteral("1.2.0"));
        QCOMPARE(r->version, QVersionNumber(1, 2, 0));
        QCOMPARE(r->notes, QStringLiteral("* Faster map loading"));
        QCOMPARE(r->pageUrl, QUrl("https://github.com/Vikvoch/FastRoute/releases/tag/v1.2.0"));
        QCOMPARE(r->installerUrl, QUrl("https://example.com/s.exe"));
        QCOMPARE(r->installerName, QStringLiteral("FastRoute-1.2.0-windows-Setup.exe"));
    }

    void tagWithoutPrefix() {
        const auto r = parseRelease(release("2.0"), QString());
        QVERIFY(r.has_value());
        QCOMPARE(r->version, QVersionNumber(2, 0));
        QVERIFY(r->installerUrl.isEmpty());  // no suffix: no installer for this platform
    }

    void missingAsset() {
        const auto r = parseRelease(release("v1.2.0"), QStringLiteral("-macos.dmg"));
        QVERIFY(r.has_value());
        QVERIFY(r->installerUrl.isEmpty());
    }

    void invalidInput() {
        QVERIFY(!parseRelease("not json", QString()).has_value());
        QVERIFY(!parseRelease(R"({"message": "Not Found"})", QString()).has_value());
        QVERIFY(!parseRelease(release("nightly"), QString()).has_value());
        QVERIFY(!parseRelease(release("v1.2.0-beta"), QString()).has_value());
    }

    void comparesVersions() {
        const auto r = parseRelease(release("v1.10.0"), QString());
        QVERIFY(r.has_value());
        QVERIFY(isNewer(*r, QStringLiteral("1.9.3")));
        QVERIFY(!isNewer(*r, QStringLiteral("1.10.0")));
        QVERIFY(!isNewer(*r, QStringLiteral("1.10.1")));
        QVERIFY(!isNewer(*r, QStringLiteral("2.0.0")));
    }
};

QTEST_GUILESS_MAIN(TestUpdate)
#include "test_update.moc"
