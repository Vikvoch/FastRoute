// Port of QuickRoute.Controls.Forms.ColorChooser / QuickRoute.UI.Forms.ColorChooser (identical forms).
#pragma once

#include "ui/widgets/ColorHandler.h"

#include <QColor>
#include <QDialog>

#include <memory>

class QLabel;
class QScrollBar;

namespace fr::ui {

class ColorWheel;

class ColorChooser : public QDialog {
    Q_OBJECT
public:
    explicit ColorChooser(QWidget* parent = nullptr);
    ~ColorChooser() override;

    QColor color() const;
    void setColor(const QColor& value);

protected:
    void paintEvent(QPaintEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;

private:
    enum class ChangeStyle { MouseMove, ARGB, AHSV, None };

    void handleMouse(QMouseEvent* e);
    void setARGBLabels(const ColorHandler::ARGB& argb);
    void setAHSVLabels(const ColorHandler::AHSV& ahsv);
    void setARGB(const ColorHandler::ARGB& argb);
    void setAHSV(const ColorHandler::AHSV& ahsv);
    static void refreshValue(QScrollBar* hsb, int value);
    static void refreshText(QLabel* lbl, int value);
    void handleHSVScroll();
    void handleARGBScroll();

    QLabel* lblBlue_;
    QLabel* lblGreen_;
    QLabel* lblRed_;
    QLabel* lblBrightness_;
    QLabel* lblSaturation_;
    QLabel* lblHue_;
    QLabel* lblAlpha_;
    QScrollBar* hsbBlue_;
    QScrollBar* hsbGreen_;
    QScrollBar* hsbRed_;
    QScrollBar* hsbBrightness_;
    QScrollBar* hsbSaturation_;
    QScrollBar* hsbHue_;
    QScrollBar* hsbAlpha_;

    ChangeStyle changeType_ = ChangeStyle::None;
    QPoint selectedPoint_;
    std::unique_ptr<ColorWheel> myColorWheel_;
    ColorHandler::ARGB argb_;
    ColorHandler::AHSV ahsv_;
};

}  // namespace fr::ui
