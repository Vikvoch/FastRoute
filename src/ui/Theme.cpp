#include "ui/Theme.h"

#include <QApplication>
#include <QFile>
#include <QFont>
#include <QHash>
#include <QPalette>
#include <QProxyStyle>
#include <QStyleFactory>

namespace fr::ui::theme {

namespace {

// Fusion with Windows-like keyboard cues: mnemonic underlines only while Alt is held.
class FastRouteStyle : public QProxyStyle {
public:
    FastRouteStyle() : QProxyStyle(QStyleFactory::create(QStringLiteral("Fusion"))) {}
    int styleHint(StyleHint hint, const QStyleOption* option, const QWidget* widget, QStyleHintReturn* returnData) const override {
        if (hint == SH_UnderlineShortcut) return 0;
        return QProxyStyle::styleHint(hint, option, widget, returnData);
    }
};

QPalette lightPalette() {
    QPalette p;
    const auto set = [&p](QPalette::ColorRole role, const QColor& c) { p.setColor(QPalette::All, role, c); };
    set(QPalette::Window, kCanvas);
    set(QPalette::WindowText, kInk);
    set(QPalette::Base, kSurface);
    set(QPalette::AlternateBase, QColor(0xFA, 0xFB, 0xFC));
    set(QPalette::Text, kInk);
    set(QPalette::Button, kSurface);
    set(QPalette::ButtonText, kInk);
    set(QPalette::BrightText, Qt::white);
    set(QPalette::Light, kSurface);
    set(QPalette::Midlight, kSubtle);
    set(QPalette::Mid, kFieldBorder);
    set(QPalette::Dark, QColor(0x9A, 0xA4, 0xAF));
    set(QPalette::Shadow, QColor(0x7D, 0x87, 0x93));
    set(QPalette::Highlight, QColor(0xFF, 0xDF, 0xC9));
    set(QPalette::HighlightedText, kInk);
    set(QPalette::Accent, kAccent);
    set(QPalette::Link, kAccentText);
    set(QPalette::LinkVisited, QColor(0x8A, 0x35, 0x08));
    // Tooltips are styled in the stylesheet; info labels in dialogs use these roles.
    set(QPalette::ToolTipBase, kAccentTint);
    set(QPalette::ToolTipText, kInk);
    set(QPalette::PlaceholderText, QColor(0x8A, 0x94, 0xA0));
    const QColor disabledText(0xA3, 0xAB, 0xB5);
    for (auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
        p.setColor(QPalette::Disabled, role, disabledText);
    p.setColor(QPalette::Disabled, QPalette::Base, kCanvas);
    p.setColor(QPalette::Disabled, QPalette::Button, kCanvas);
    return p;
}

QFont appFont() {
    QFont f;
    // Segoe UI Variable is the Windows 11 UI font; Segoe UI is its Windows 10 predecessor.
    f.setFamilies({QStringLiteral("Segoe UI Variable Text"), QStringLiteral("Segoe UI"), QStringLiteral("Inter"),
                   QStringLiteral("Helvetica Neue"), QStringLiteral("Arial")});
    f.setPointSizeF(9.75);  // 13 px at 96 dpi
    return f;
}

}  // namespace

void apply(QApplication& app) {
    app.setStyle(new FastRouteStyle());
    app.setPalette(lightPalette());
    app.setFont(appFont());
    QFile qss(QStringLiteral(":/theme/light.qss"));
    if (qss.open(QIODevice::ReadOnly)) app.setStyleSheet(QString::fromUtf8(qss.readAll()));
}

QIcon icon(const QString& name) {
    const QString base = QStringLiteral(":/icons/svg/") + name;
    if (!QFile::exists(base + QStringLiteral(".svg"))) return QIcon();
    QIcon i;
    i.addFile(base + QStringLiteral(".svg"), QSize(), QIcon::Normal, QIcon::Off);
    i.addFile(base + QStringLiteral("_on.svg"), QSize(), QIcon::Normal, QIcon::On);
    i.addFile(base + QStringLiteral("_on.svg"), QSize(), QIcon::Active, QIcon::On);
    return i;
}

QIcon legacyIcon(const QString& legacyName) {
    static const QHash<QString, QString> map = {
        {"menuFileNew", "new"},
        {"toolStripNew", "new"},
        {"menuFileOpen", "open"},
        {"toolStripOpen", "open"},
        {"menuFileSave", "save"},
        {"toolStripSave", "save"},
        {"menuEditUndo", "undo"},
        {"toolStripUndo", "undo"},
        {"menuEditRedo", "redo"},
        {"toolStripRedo", "redo"},
        {"menuHelpHelp", "help"},
        {"toolStripHelp", "help"},
        {"menuToolsOpenInGoogleEarth", "globe"},
        {"toolStripOpenInGoogleEarth", "globe"},
        {"menuViewFullScreen", "fullscreen"},
        {"toolStripFullScreen", "fullscreen"},
        {"menuViewRightPanelVisible", "panel-right"},
        {"toolStripRightPanelVisible", "panel-right"},
        {"menuViewBottomPanelVisible", "panel-bottom"},
        {"toolStripBottomPanelVisible", "panel-bottom"},
        {"toolStripToolPointer", "pointer"},
        {"toolStripToolAdjustRoute", "adjust"},
        {"toolStripToolLap", "lap"},
        {"toolStripToolCut", "cut"},
        {"toolStripToolZoomIn", "zoom-in"},
        {"toolStripToolZoomOut", "zoom-out"},
        {"colorRangeIntervalButton", "range"},
        {"toolStripAutoAdjustColorRangeInterval", "auto"},
        {"routeLineWidthLabel", "line-width"},
        {"routeLineMaskVisible", "mask"},
        {"secondaryColorCodingAttributeLabel", "layers"},
        {"smoothingIntervalLengthLabel", "smoothing"},
        {"circleTimeRadiusLabel", "circle-time"},
        {"exportLapHistogramImage", "image"},
        {"toolStripApplicationSettings", "settings"},
    };
    const auto it = map.constFind(legacyName);
    if (it != map.constEnd()) {
        QIcon i = icon(it.value());
        if (!i.isNull()) return i;
    }
    return QIcon(QStringLiteral(":/icons/") + legacyName + QStringLiteral(".png"));
}

}  // namespace fr::ui::theme
