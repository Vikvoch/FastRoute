// Port of QuickRoute.Controls.ColorRangeIntervalSlider and ToolstripColorRangeIntervalSlider.
#pragma once

#include "core/Fwd.h"

#include <QWidget>
#include <QWidgetAction>

#include <cstddef>

class QMouseEvent;

namespace fr::ui {

class ColorRangeIntervalSlider : public QWidget {
    Q_OBJECT
public:
    explicit ColorRangeIntervalSlider(QWidget* parent = nullptr);
    ~ColorRangeIntervalSlider() override;

    double minValue() const { return minValue_; }
    void setMinValue(double v) { minValue_ = v; }
    double maxValue() const { return maxValue_; }
    void setMaxValue(double v) { maxValue_ = v; }

    const ColorRangePtr& colorRange() const { return colorRange_; }
    void setColorRange(const ColorRangePtr& value);

    const numeric::ScaleCreatorBasePtr& scaleCreator() const { return scaleCreator_; }
    void setScaleCreator(const numeric::ScaleCreatorBasePtr& value);

    const numeric::NumericConverterPtr& numericConverter() const { return numericConverter_; }
    void setNumericConverter(const numeric::NumericConverterPtr& value);

    double alphaAdjustment() const { return alphaAdjustment_; }
    void setAlphaAdjustment(double value);  // clamped to [-1, 1]

    bool preventRedraw() const { return preventRedraw_; }
    void setPreventRedraw(bool value);

    // C# Refresh()/Draw(): repaint now (unless preventRedraw).
    void draw();

    QSize sizeHint() const override { return QSize(288, 34); }

signals:
    void colorRangeStartValueChanged();
    void colorRangeEndValueChanged();
    void colorRangeStartValueChanging();
    void colorRangeEndValueChanging();
    void colorRangeClicked(QMouseEvent* e);

protected:
    void paintEvent(QPaintEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;

private:
    enum class SliderType { Start, End, None };
    static constexpr int MouseCloseness = 16;

    double xToValue(int x) const;
    int valueToX(double value) const;
    void createColorRangeRectangle();
    void drawSlider(QPainter& g, const QPoint& p) const;
    void connectColorRange();
    void disconnectColorRange();
    void colorRangeStartValueChangedHandler();
    void colorRangeEndValueChangedHandler();

    double minValue_ = 0.0;
    double maxValue_ = 1.0;
    ColorRangePtr colorRange_;
    std::size_t startToken_ = 0, endToken_ = 0;
    bool connected_ = false;
    QRect colorRangeRectangle_;
    SliderType currentSlider_ = SliderType::None;
    numeric::ScaleCreatorBasePtr scaleCreator_;
    const QSize sliderSize_ = QSize(11, 6);
    numeric::NumericConverterPtr numericConverter_;
    double alphaAdjustment_ = 0.0;
    bool preventRedraw_ = false;
};

// ToolStripControlHost wrapper -> QWidgetAction hosting a ColorRangeIntervalSlider (default size 200 x 24).
// The slider is the action's default widget, so the action can be added to exactly one toolbar.
class ToolstripColorRangeIntervalSlider : public QWidgetAction {
    Q_OBJECT
public:
    explicit ToolstripColorRangeIntervalSlider(QObject* parent = nullptr);

    ColorRangeIntervalSlider* sliderControl() const { return slider_; }

signals:
    void colorRangeStartValueChanged();
    void colorRangeEndValueChanged();
    void colorRangeStartValueChanging();
    void colorRangeEndValueChanging();
    void colorRangeClicked(QMouseEvent* e);

private:
    ColorRangeIntervalSlider* slider_;
};

}  // namespace fr::ui
