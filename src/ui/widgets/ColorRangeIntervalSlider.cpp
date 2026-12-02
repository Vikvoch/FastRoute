#include "ui/widgets/ColorRangeIntervalSlider.h"

#include "core/ColorRange.h"
#include "core/Gradient.h"
#include "core/numeric/DoubleScaleCreator.h"
#include "core/numeric/NumericConverter.h"
#include "core/numeric/ScaleCreatorBase.h"

#include <QFontMetricsF>
#include <QMouseEvent>
#include <QPainter>
#include <QPolygon>

#include <algorithm>
#include <cmath>

namespace fr::ui {

ColorRangeIntervalSlider::ColorRangeIntervalSlider(QWidget* parent) : QWidget(parent) {
    QFont f = font();
    f.setPointSizeF(7.5);
    setFont(f);
    resize(288, 34);
    colorRange_ = std::make_shared<ColorRange>(std::make_shared<Gradient>(Qt::white, Qt::black), 0.0, 1.0);
    connectColorRange();
    scaleCreator_ = std::make_shared<numeric::DoubleScaleCreator>(0.0, 1.0, 11, false);
    createColorRangeRectangle();
}

ColorRangeIntervalSlider::~ColorRangeIntervalSlider() { disconnectColorRange(); }

void ColorRangeIntervalSlider::connectColorRange() {
    if (!colorRange_) return;
    startToken_ = colorRange_->startValueChanged.connect([this](ColorRange*) { colorRangeStartValueChangedHandler(); });
    endToken_ = colorRange_->endValueChanged.connect([this](ColorRange*) { colorRangeEndValueChangedHandler(); });
    connected_ = true;
}

void ColorRangeIntervalSlider::disconnectColorRange() {
    if (colorRange_ && connected_) {
        colorRange_->startValueChanged.disconnect(startToken_);
        colorRange_->endValueChanged.disconnect(endToken_);
    }
    connected_ = false;
}

void ColorRangeIntervalSlider::setColorRange(const ColorRangePtr& value) {
    disconnectColorRange();
    colorRange_ = value;
    connectColorRange();
    draw();
}

void ColorRangeIntervalSlider::setScaleCreator(const numeric::ScaleCreatorBasePtr& value) {
    scaleCreator_ = value;
    draw();
}

void ColorRangeIntervalSlider::setNumericConverter(const numeric::NumericConverterPtr& value) {
    numericConverter_ = value;
    draw();
}

void ColorRangeIntervalSlider::setAlphaAdjustment(double value) { alphaAdjustment_ = std::min(1.0, std::max(-1.0, value)); }

void ColorRangeIntervalSlider::setPreventRedraw(bool value) {
    preventRedraw_ = value;
    draw();
}

void ColorRangeIntervalSlider::draw() {
    if (!preventRedraw_) update();
}

void ColorRangeIntervalSlider::paintEvent(QPaintEvent*) {
    // FastRoute: while preventRedraw is set the original kept showing the last back buffer; Qt repaints whatever
    // the current state is (preventRedraw only suppresses explicit redraw requests).
    QPainter g(this);
    g.setRenderHint(QPainter::TextAntialiasing);
    g.fillRect(rect(), palette().color(QPalette::Base));
    if (!colorRange_ || !colorRange_->gradient()) return;
    const double length = colorRange_->endValue() - colorRange_->startValue();
    const double startLocation = 0.0 - (colorRange_->startValue() - minValue_) / length;
    const double endLocation = 1.0 + (maxValue_ - colorRange_->endValue()) / length;
    const int bottom = colorRangeRectangle_.y() + colorRangeRectangle_.height();  // .NET Bottom
    const int right = colorRangeRectangle_.x() + colorRangeRectangle_.width();    // .NET Right
    Gradient::fillCheckerboardRectangle(g, colorRangeRectangle_, 8);
    colorRange_->gradient()->draw(g, colorRangeRectangle_, startLocation, endLocation, Gradient::Direction::Horizontal, alphaAdjustment_);
    drawSlider(g, QPoint(valueToX(colorRange_->startValue()), bottom + 1));
    drawSlider(g, QPoint(valueToX(colorRange_->endValue()), bottom + 1));
    g.setPen(palette().color(QPalette::Mid));
    g.setBrush(Qt::NoBrush);
    g.drawRect(QRect(colorRangeRectangle_.left() - 1, colorRangeRectangle_.top() - 1, colorRangeRectangle_.width() + 1,
                     colorRangeRectangle_.height() + 1));
    if (!scaleCreator_) return;

    const QFontMetricsF fm(font());
    double textWidth = 0.0, textHeight = 0.0;
    int y;
    if (!numericConverter_) {
        y = colorRangeRectangle_.top();
    } else {
        textWidth = fm.horizontalAdvance(numericConverter_->toString(scaleCreator_->lastMarkerValue()) + QStringLiteral("    "));
        textHeight = fm.height();
        y = colorRangeRectangle_.top() + static_cast<int>(textHeight);
    }
    double lastX = colorRangeRectangle_.left() - textWidth / 2.0;
    const QPen linePen(QColor(0x1B, 0x2A, 0x3A, 110));
    if (scaleCreator_->markerInterval() <= 0.0) return;  // FastRoute: guard against an endless loop
    for (double value = scaleCreator_->firstMarkerValue(); value <= scaleCreator_->lastMarkerValue(); value += scaleCreator_->markerInterval()) {
        g.setPen(linePen);
        g.drawLine(valueToX(value), y, valueToX(value), bottom);
        if (numericConverter_) {
            const double x = valueToX(value);
            if (x > lastX + textWidth && x + textWidth / 2.0 < right) {
                g.setPen(palette().color(QPalette::PlaceholderText));
                g.drawText(QRectF(x - textWidth / 2.0, colorRangeRectangle_.top(), 1000.0, textHeight + 2),
                           Qt::AlignLeft | Qt::AlignTop | Qt::TextSingleLine, QStringLiteral("  ") + numericConverter_->toString(value));
                lastX = x;
            }
        }
    }
}

double ColorRangeIntervalSlider::xToValue(int x) const {
    return minValue_ + static_cast<double>(x - colorRangeRectangle_.left()) / colorRangeRectangle_.width() * (maxValue_ - minValue_);
}

int ColorRangeIntervalSlider::valueToX(double value) const {
    return colorRangeRectangle_.left() + static_cast<int>((value - minValue_) / (maxValue_ - minValue_) * colorRangeRectangle_.width());
}

void ColorRangeIntervalSlider::createColorRangeRectangle() {
    const int halfSlider = sliderSize_.width() / 2 + 1;
    colorRangeRectangle_ = QRect(halfSlider, 1, width() - 2 * halfSlider, height() - sliderSize_.height() - 2);
}

void ColorRangeIntervalSlider::drawSlider(QPainter& g, const QPoint& p) const {
    const QPolygon points({p, QPoint(p.x() + sliderSize_.width() / 2, p.y() + sliderSize_.height()),
                           QPoint(p.x() - sliderSize_.width() / 2, p.y() + sliderSize_.height())});
    g.save();
    g.setRenderHint(QPainter::Antialiasing);
    g.setPen(Qt::NoPen);
    g.setBrush(palette().color(QPalette::WindowText));
    g.drawPolygon(points);
    g.restore();
}

void ColorRangeIntervalSlider::mousePressEvent(QMouseEvent* e) {
    if (!colorRange_) return;
    const QPoint pos = e->position().toPoint();
    if (colorRangeRectangle_.contains(pos)) {
        emit colorRangeClicked(e);
        return;
    }
    const int startDistance = std::abs(pos.x() - valueToX(colorRange_->startValue()));
    const int endDistance = std::abs(pos.x() - valueToX(colorRange_->endValue()));
    if (startDistance < endDistance && startDistance < MouseCloseness) {
        currentSlider_ = SliderType::Start;
        colorRange_->setStartValue(std::max(minValue_, std::min(maxValue_, xToValue(pos.x()))));
        draw();
    } else if (endDistance < MouseCloseness) {
        currentSlider_ = SliderType::End;
        colorRange_->setEndValue(std::max(minValue_, std::min(maxValue_, xToValue(pos.x()))));
        draw();
    } else {
        currentSlider_ = SliderType::None;
    }
}

void ColorRangeIntervalSlider::mouseMoveEvent(QMouseEvent* e) {
    if (!colorRange_) return;
    const int x = e->position().toPoint().x();
    switch (currentSlider_) {
    case SliderType::Start:
        colorRange_->setStartValue(std::max(minValue_, std::min(maxValue_, xToValue(x))));
        draw();
        break;
    case SliderType::End:
        colorRange_->setEndValue(std::max(minValue_, std::min(maxValue_, xToValue(x))));
        draw();
        break;
    default:
        break;
    }
}

void ColorRangeIntervalSlider::mouseReleaseEvent(QMouseEvent*) {
    if (currentSlider_ == SliderType::Start) emit colorRangeStartValueChanged();
    else if (currentSlider_ == SliderType::End) emit colorRangeEndValueChanged();
    currentSlider_ = SliderType::None;
}

void ColorRangeIntervalSlider::resizeEvent(QResizeEvent* e) {
    QWidget::resizeEvent(e);
    createColorRangeRectangle();
}

void ColorRangeIntervalSlider::colorRangeStartValueChangedHandler() {
    draw();
    if (currentSlider_ == SliderType::None) emit colorRangeStartValueChanged();
    else emit colorRangeStartValueChanging();
}

void ColorRangeIntervalSlider::colorRangeEndValueChangedHandler() {
    draw();
    if (currentSlider_ == SliderType::None) emit colorRangeEndValueChanged();
    else emit colorRangeEndValueChanging();
}

ToolstripColorRangeIntervalSlider::ToolstripColorRangeIntervalSlider(QObject* parent) : QWidgetAction(parent) {
    slider_ = new ColorRangeIntervalSlider();
    slider_->setFixedSize(200, 24);  // DefaultSize
    setDefaultWidget(slider_);
    connect(slider_, &ColorRangeIntervalSlider::colorRangeStartValueChanged, this, &ToolstripColorRangeIntervalSlider::colorRangeStartValueChanged);
    connect(slider_, &ColorRangeIntervalSlider::colorRangeEndValueChanged, this, &ToolstripColorRangeIntervalSlider::colorRangeEndValueChanged);
    connect(slider_, &ColorRangeIntervalSlider::colorRangeStartValueChanging, this, &ToolstripColorRangeIntervalSlider::colorRangeStartValueChanging);
    connect(slider_, &ColorRangeIntervalSlider::colorRangeEndValueChanging, this, &ToolstripColorRangeIntervalSlider::colorRangeEndValueChanging);
    connect(slider_, &ColorRangeIntervalSlider::colorRangeClicked, this, &ToolstripColorRangeIntervalSlider::colorRangeClicked);
}

}  // namespace fr::ui
