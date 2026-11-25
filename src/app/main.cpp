// FastRoute entry point (temporary stub - replaced when the UI port lands).
#include <QApplication>
#include <QLabel>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName("FastRoute");
    QApplication::setOrganizationName("FastRoute");
    QLabel label("FastRoute");
    label.show();
    return QApplication::exec();
}
