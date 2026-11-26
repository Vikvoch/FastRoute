// Port of QuickRoute.Controls.Forms.ColorWheel: draws the hue/saturation wheel, brightness and alpha bars of
// the ColorChooser onto the owner's painter and translates mouse positions to colors.
#pragma once

#include "ui/widgets/ColorHandler.h"

#include <QColor>
#include <QImage>
#include <QPoint>
#include <QRect>

#include <functional>

class QPainter;

namespace fr::ui {

class ColorWheel {
public:
    enum class MouseState {
        MouseUp,
        ClickOnColor,
        DragInColor,
        ClickOnBrightness,
        DragInBrightness,
        ClickOnAlpha,
        DragInAlpha,
        ClickOutsideRegion,
        DragOutsideRegion
    };

    ColorWheel(const QRect& colorRectangle, const QRect& brightnessRectangle, const QRect& alphaRectangle,
               const QRect& selectedColorRectangle);

    // C# event ColorChanged (sender omitted).
    std::function<void(const ColorHandler::ARGB&, const ColorHandler::AHSV&)> colorChanged;

    QColor color() const { return selectedColor_; }

    void setMouseUp() { currentState_ = MouseState::MouseUp; }

    void draw(QPainter& g, const ColorHandler::AHSV& ahsv);
    void draw(QPainter& g, const ColorHandler::ARGB& argb);
    // A null mousePoint (0, 0) is "empty" like System.Drawing.Point.IsEmpty.
    void draw(QPainter& g, const QPoint& mousePoint);

    // FastRoute: the coordinate/color update part of draw(g, AHSV) without painting, so that color() is valid
    // before the first paint.
    void calcCoordsAndUpdate(const ColorHandler::AHSV& ahsv);

private:
    void onColorChanged(const ColorHandler::ARGB& argb, const ColorHandler::AHSV& ahsv);
    QPoint calcBrightnessPoint(int brightness) const;
    QPoint calcAlphaPoint(int alpha) const;
    void updateDisplay(QPainter& g);
    void drawSelectedColorRectangle(QPainter& g, const QColor& color);
    void drawBrightnessLinearGradient(QPainter& g, QColor topColor);
    void drawAlphaLinearGradient(QPainter& g, const QColor& color);
    static void drawCheckerboard(QPainter& g, const QRect& rect);
    static int calcDegrees(const QPoint& pt);
    void createGradient();
    static QPoint getPoint(double degrees, double radius, const QPoint& centerPoint);
    static void drawColorPointer(QPainter& g, const QPoint& pt);
    static void drawBarPointer(QPainter& g, const QPoint& pt);

    QRect brightnessRegionRect_;
    QRect alphaRegionRect_;
    QImage colorImage_;
    MouseState currentState_ = MouseState::MouseUp;
    QPoint centerPoint_;
    int radius_ = 0;
    QRect colorRectangle_;
    QRect brightnessRectangle_;
    QRect alphaRectangle_;
    QRect selectedColorRectangle_;
    int brightnessX_ = 0;
    double brightnessScaling_ = 0.0;
    int alphaX_ = 0;
    double alphaScaling_ = 0.0;
    QColor selectedColor_ = Qt::white;
    QColor fullColor_;
    ColorHandler::ARGB argb_;
    ColorHandler::AHSV ahsv_;
    QPoint colorPoint_;
    QPoint brightnessPoint_;
    QPoint alphaPoint_;
    int brightness_ = 0;
    int brightnessMin_ = 0;
    int brightnessMax_ = 0;
    int alpha_ = 0;
    int alphaMin_ = 0;
    int alphaMax_ = 0;
};

}  // namespace fr::ui
