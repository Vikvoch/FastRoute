// FastRoute entry point (port of QuickRoute.UI.Program + the startup part of Main's constructor).
#include <QApplication>
#include <QIcon>
#include <QSettings>
#include <QTimer>

#include "core/ApplicationSettings.h"
#include "ui/MainWindow.h"
#include "ui/ResxTranslator.h"
#include "ui/Theme.h"
#include "app/version.h"

namespace {
// Language chosen in the installer (installer/FastRoute.iss writes it for the current user or all users).
QString installerLanguage() {
#ifdef Q_OS_WIN
    for (const char* root : {"HKEY_CURRENT_USER", "HKEY_LOCAL_MACHINE"}) {
        const QSettings reg(QString::fromLatin1(root) + QStringLiteral("\\Software\\FastRoute"), QSettings::NativeFormat);
        const QString lang = reg.value(QStringLiteral("InstallerLanguage")).toString();
        if (!lang.isEmpty()) return lang;
    }
#endif
    return QString();
}
}  // namespace

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    // No organization name: settings go to <AppData>/Roaming/FastRoute.
    QApplication::setApplicationName("FastRoute");
    QApplication::setApplicationVersion(QStringLiteral(FASTROUTE_VERSION));
    QApplication::setWindowIcon(QIcon(":/FastRoute.ico"));
    fr::ui::theme::apply(app);

    fr::ApplicationSettingsPtr settings = fr::ApplicationSettings::load();

    // UI culture: stored setting, else the language chosen in the installer, else the system language if a
    // translation exists, else English.
    if (settings->uiCulture().isEmpty()) {
        const QString lang = installerLanguage();
        settings->setUiCulture(lang.isEmpty() ? fr::ui::ResxTranslator::defaultUiCulture() : lang);
    }
    auto* translator = new fr::ui::ResxTranslator(&app);
    if (translator->loadLanguage(settings->uiCulture())) QApplication::installTranslator(translator);

    fr::ui::MainWindow window(settings);
    if (settings->windowState() == fr::FormWindowState::Maximized || settings->windowSize().width() <= 100)
        window.showMaximized();  // Main_Load: WindowState = Maximized
    else
        window.show();

    QStringList args = QApplication::arguments();
    args.removeFirst();
    // Look for a newer version in the background, but not in a window another FastRoute opened for a map.
    if (args.isEmpty() || !args.first().startsWith(QLatin1Char('/'))) window.checkForUpdatesAtStartup();

    if (!args.isEmpty()) QTimer::singleShot(0, &window, [&window, args] { window.handleCommandLine(args); });

    return QApplication::exec();
}
