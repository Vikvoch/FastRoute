// Port of QuickRoute.Controls.Forms.ColorHandler (ARGB <-> AHSV conversion, all components 0..255).
#pragma once

#include <QColor>
#include <QString>

namespace fr::ui {

class ColorHandler {
public:
    struct ARGB {
        int alpha = 0, red = 0, green = 0, blue = 0;
        ARGB() = default;
        ARGB(int a, int r, int g, int b) : alpha(a), red(r), green(g), blue(b) {}
        QString toString() const { return QStringLiteral("(%1, %2, %3, %4)").arg(alpha).arg(red).arg(green).arg(blue); }
    };

    struct AHSV {
        int alpha = 0, hue = 0, saturation = 0, value = 0;
        AHSV() = default;
        AHSV(int a, int h, int s, int v) : alpha(a), hue(h), saturation(s), value(v) {}
        QString toString() const { return QStringLiteral("(%1, %2, %3, %4)").arg(alpha).arg(hue).arg(saturation).arg(value); }
    };

    static ARGB AHSVtoARGB(int a, int h, int s, int v) { return AHSVtoARGB(AHSV(a, h, s, v)); }
    static ARGB AHSVtoARGB(const AHSV& ahsv);
    static QColor AHSVtoColor(const AHSV& ahsv);
    static QColor AHSVtoColor(int a, int h, int s, int v) { return AHSVtoColor(AHSV(a, h, s, v)); }
    static AHSV ARGBtoAHSV(const ARGB& argb);
};

}  // namespace fr::ui
