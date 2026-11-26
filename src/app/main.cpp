// FastRoute entry point (port of QuickRoute.UI.Program + the startup part of Main's constructor).
#include <QApplication>
#include <QIcon>
#include <QStyleFactory>
#include <QTimer>

#include "core/ApplicationSettings.h"
#include "ui/MainWindow.h"
#include "ui/ResxTranslator.h"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    // No organization name: settings go to <AppData>/Roaming/FastRoute.
    QApplication::setApplicationName("FastRoute");
    QApplication::setApplicationVersion("1.0.0");
    QApplication::setWindowIcon(QIcon(":/FastRoute.ico"));
#ifndef Q_OS_WIN
    QApplication::setStyle(QStyleFactory::create("Fusion"));
#endif

    fr::ApplicationSettingsPtr settings = fr::ApplicationSettings::load();

    // UI culture: stored setting, else the system language if a translation exists, else English.
    if (settings->uiCulture().isEmpty()) settings->setUiCulture(fr::ui::ResxTranslator::defaultUiCulture());
    auto* translator = new fr::ui::ResxTranslator(&app);
    if (translator->loadLanguage(settings->uiCulture())) QApplication::installTranslator(translator);

    fr::ui::MainWindow window(settings);
    if (settings->windowState() == fr::FormWindowState::Maximized || settings->windowSize().width() <= 100)
        window.showMaximized();  // Main_Load: WindowState = Maximized
    else
        window.show();

    QStringList args = QApplication::arguments();
    args.removeFirst();
    if (!args.isEmpty()) QTimer::singleShot(0, &window, [&window, args] { window.handleCommandLine(args); });

    return QApplication::exec();
}
