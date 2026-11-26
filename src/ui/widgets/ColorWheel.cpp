#include "ui/widgets/ColorWheel.h"

#include <QLinearGradient>
#include <QPainter>
#include <QPolygon>

#include <algorithm>
#include <cmath>

namespace fr::ui {

namespace {
constexpr double DegreesPerRadian = 180.0 / M_PI;

// .NET Rectangle semantics: Right = X + Width, Bottom = Y + Height.
int rightOf(const QRect& r) { return r.x() + r.width(); }
int bottomOf(const QRect& r) { return r.y() + r.height(); }

bool ellipseContains(const QRect& r, const QPoint& p) {
    const double rx = r.width() / 2.0, ry = r.height() / 2.0;
    if (rx <= 0 || ry <= 0) return false;
    const double dx = (p.x() + 0.5 - (r.x() + rx)) / rx, dy = (p.y() + 0.5 - (r.y() + ry)) / ry;
    return dx * dx + dy * dy <= 1.0;
}
}  // namespace

ColorWheel::ColorWheel(const QRect& colorRectangle, const QRect& brightnessRectangle, const QRect& alphaRectangle,
                       const QRect& selectedColorRectangle)
    : colorRectangle_(colorRectangle),
      brightnessRectangle_(brightnessRectangle),
      alphaRectangle_(alphaRectangle),
      selectedColorRectangle_(selectedColorRectangle) {
    radius_ = std::min(colorRectangle.width(), colorRectangle.height()) / 2;
    centerPoint_ = colorRectangle.topLeft() + QPoint(radius_, radius_);
    colorPoint_ = centerPoint_;
    brightnessMin_ = brightnessRectangle_.top();
    brightnessMax_ = bottomOf(brightnessRectangle_);
    brightnessRegionRect_ = QRect(brightnessRectangle.left(), brightnessRectangle.top() - 10, brightnessRectangle.width() + 10,
                                  brightnessRectangle.height() + 20);
    brightnessX_ = brightnessRectangle.left() + brightnessRectangle.width();
    brightnessScaling_ = 255.0 / (brightnessMax_ - brightnessMin_);
    brightnessPoint_ = QPoint(brightnessX_, brightnessMax_);
    alphaMin_ = alphaRectangle_.top();
    alphaMax_ = bottomOf(alphaRectangle_);
    alphaRegionRect_ = QRect(alphaRectangle.left(), alphaRectangle.top() - 10, alphaRectangle.width() + 10, alphaRectangle.height() + 20);
    alphaX_ = alphaRectangle.left() + alphaRectangle.width();
    alphaScaling_ = 255.0 / (alphaMax_ - alphaMin_);
    alphaPoint_ = QPoint(alphaX_, alphaMax_);
    createGradient();
}

void ColorWheel::onColorChanged(const ColorHandler::ARGB& argb, const ColorHandler::AHSV& ahsv) {
    if (colorChanged) colorChanged(argb, ahsv);
}

void ColorWheel::draw(QPainter& g, const ColorHandler::AHSV& ahsv) {
    calcCoordsAndUpdate(ahsv);
    updateDisplay(g);
}

void ColorWheel::draw(QPainter& g, const ColorHandler::ARGB& argb) {
    calcCoordsAndUpdate(ColorHandler::ARGBtoAHSV(argb));
    updateDisplay(g);
}

void ColorWheel::draw(QPainter& g, const QPoint& mousePoint) {
    QPoint newColorPoint = colorPoint_;
    QPoint newBrightnessPoint = brightnessPoint_;
    QPoint newAlphaPoint = alphaPoint_;
    if (currentState_ == MouseState::MouseUp && !mousePoint.isNull()) {
        // The original accumulates the shapes in one GraphicsPath, so the brightness region also contains the
        // wheel and the alpha region contains both; checking in this order makes that irrelevant.
        if (ellipseContains(colorRectangle_, mousePoint)) currentState_ = MouseState::ClickOnColor;
        else if (brightnessRegionRect_.contains(mousePoint)) currentState_ = MouseState::ClickOnBrightness;
        else if (alphaRegionRect_.contains(mousePoint)) currentState_ = MouseState::ClickOnAlpha;
        else currentState_ = MouseState::ClickOutsideRegion;
    }
    switch (currentState_) {
    case MouseState::ClickOnBrightness:
    case MouseState::DragInBrightness: {
        QPoint p = mousePoint;
        if (p.y() < brightnessMin_) p.setY(brightnessMin_);
        else if (p.y() > brightnessMax_) p.setY(brightnessMax_);
        newBrightnessPoint = QPoint(brightnessX_, p.y());
        brightness_ = static_cast<int>((brightnessMax_ - p.y()) * brightnessScaling_);
        ahsv_.value = brightness_;
        argb_ = ColorHandler::AHSVtoARGB(ahsv_);
        break;
    }
    case MouseState::ClickOnAlpha:
    case MouseState::DragInAlpha: {
        QPoint p = mousePoint;
        if (p.y() < alphaMin_) p.setY(alphaMin_);
        else if (p.y() > alphaMax_) p.setY(alphaMax_);
        newAlphaPoint = QPoint(alphaX_, p.y());
        alpha_ = static_cast<int>((alphaMax_ - p.y()) * alphaScaling_);
        ahsv_.alpha = alpha_;
        argb_ = ColorHandler::AHSVtoARGB(ahsv_);
        break;
    }
    case MouseState::ClickOnColor:
    case MouseState::DragInColor: {
        newColorPoint = mousePoint;
        const QPoint pt(mousePoint.x() - centerPoint_.x(), mousePoint.y() - centerPoint_.y());
        const int degrees = calcDegrees(pt);
        double distance = std::sqrt(static_cast<double>(pt.x() * pt.x() + pt.y() * pt.y())) / radius_;
        if (currentState_ == MouseState::DragInColor && distance > 1.0) {
            distance = 1.0;
            newColorPoint = getPoint(degrees, radius_, centerPoint_);
        }
        ahsv_.hue = degrees * 255 / 360;
        ahsv_.saturation = static_cast<int>(distance * 255.0);
        ahsv_.value = brightness_;
        argb_ = ColorHandler::AHSVtoARGB(ahsv_);
        fullColor_ = ColorHandler::AHSVtoColor(ahsv_.alpha, ahsv_.hue, ahsv_.saturation, 255);
        break;
    }
    default:
        break;
    }
    selectedColor_ = ColorHandler::AHSVtoColor(ahsv_);
    onColorChanged(argb_, ahsv_);
    switch (currentState_) {
    case MouseState::ClickOnBrightness: currentState_ = MouseState::DragInBrightness; break;
    case MouseState::ClickOnAlpha: currentState_ = MouseState::DragInAlpha; break;
    case MouseState::ClickOnColor: currentState_ = MouseState::DragInColor; break;
    case MouseState::ClickOutsideRegion: currentState_ = MouseState::DragOutsideRegion; break;
    default: break;
    }
    colorPoint_ = newColorPoint;
    brightnessPoint_ = newBrightnessPoint;
    alphaPoint_ = newAlphaPoint;
    updateDisplay(g);
}

QPoint ColorWheel::calcBrightnessPoint(int brightness) const {
    return QPoint(brightnessX_, static_cast<int>(brightnessMax_ - brightness / brightnessScaling_));
}

QPoint ColorWheel::calcAlphaPoint(int alpha) const {
    return QPoint(alphaX_, static_cast<int>(alphaMax_ - alpha / alphaScaling_));
}

void ColorWheel::updateDisplay(QPainter& g) {
    g.drawImage(colorRectangle_, colorImage_);
    drawSelectedColorRectangle(g, selectedColor_);
    drawBrightnessLinearGradient(g, fullColor_);
    drawAlphaLinearGradient(g, selectedColor_);
    drawColorPointer(g, colorPoint_);
    drawBarPointer(g, brightnessPoint_);
    drawBarPointer(g, alphaPoint_);
}

void ColorWheel::calcCoordsAndUpdate(const ColorHandler::AHSV& ahsv) {
    ahsv_ = ahsv;
    colorPoint_ = getPoint(ahsv.hue / 255.0 * 360.0, ahsv.saturation / 255.0 * radius_, centerPoint_);
    brightnessPoint_ = calcBrightnessPoint(ahsv.value);
    brightness_ = ahsv.value;
    selectedColor_ = ColorHandler::AHSVtoColor(ahsv);
    argb_ = ColorHandler::AHSVtoARGB(ahsv);
    fullColor_ = ColorHandler::AHSVtoColor(ahsv.alpha, ahsv.hue, ahsv.saturation, 255);
    alphaPoint_ = calcAlphaPoint(ahsv.alpha);
    alpha_ = ahsv.alpha;
}

void ColorWheel::drawCheckerboard(QPainter& g, const QRect& rect) {
    const QColor colors[2] = {QColor(211, 211, 211) /* LightGray */, Qt::white};
    constexpr int boxSize = 8;
    int index = 0;
    int row = 0;
    for (int y = rect.top(); y <= bottomOf(rect); y += boxSize) {
        for (int x = rect.left(); x <= rightOf(rect); x += boxSize) {
            const int w = std::min(boxSize, rightOf(rect) - x), h = std::min(boxSize, bottomOf(rect) - y);
            if (w > 0 && h > 0) g.fillRect(x, y, w, h, colors[index]);
            index = (index + 1) % 2;
        }
        row++;
        index = row % 2;
    }
}

void ColorWheel::drawSelectedColorRectangle(QPainter& g, const QColor& color) {
    drawCheckerboard(g, selectedColorRectangle_);
    g.fillRect(selectedColorRectangle_, color);
}

void ColorWheel::drawBrightnessLinearGradient(QPainter& g, QColor topColor) {
    topColor.setAlpha(255);
    QLinearGradient gradient(brightnessRectangle_.left(), brightnessRectangle_.top(), brightnessRectangle_.left(),
                             bottomOf(brightnessRectangle_));
    gradient.setColorAt(0.0, topColor);
    gradient.setColorAt(1.0, Qt::black);
    g.fillRect(brightnessRectangle_, gradient);
}

void ColorWheel::drawAlphaLinearGradient(QPainter& g, const QColor& color) {
    drawCheckerboard(g, alphaRectangle_);
    QColor opaque = color, transparent = color;
    opaque.setAlpha(255);
    transparent.setAlpha(0);
    QLinearGradient gradient(alphaRectangle_.left(), alphaRectangle_.top(), alphaRectangle_.left(), bottomOf(alphaRectangle_));
    gradient.setColorAt(0.0, opaque);
    gradient.setColorAt(1.0, transparent);
    g.fillRect(alphaRectangle_, gradient);
}

int ColorWheel::calcDegrees(const QPoint& pt) {
    if (pt.x() == 0) return pt.y() > 0 ? 270 : 90;
    int degrees = static_cast<int>(-std::atan(static_cast<double>(pt.y()) / pt.x()) * DegreesPerRadian);
    if (pt.x() < 0) degrees += 180;
    return (degrees + 360) % 360;
}

void ColorWheel::createGradient() {
    // FastRoute: the original fills the ellipse with a PathGradientBrush (white centre, 1536 fully saturated hues
    // on the rim, linear interpolation in between). Qt has no path gradient, so the same interpolation is computed
    // per pixel.
    const int w = colorRectangle_.width(), h = colorRectangle_.height();
    QImage image(w, h, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    const double rx = w / 2.0, ry = h / 2.0;
    for (int y = 0; y < h; y++) {
        auto* line = reinterpret_cast<QRgb*>(image.scanLine(y));
        for (int x = 0; x < w; x++) {
            const double dx = x + 0.5 - rx, dy = y + 0.5 - ry;
            if ((dx / rx) * (dx / rx) + (dy / ry) * (dy / ry) > 1.0) continue;
            double angle = std::atan2(-dy, dx) * DegreesPerRadian;
            if (angle < 0) angle += 360.0;
            const QColor hueColor = ColorHandler::AHSVtoColor(255, static_cast<int>(angle / 360.0 * 255.0), 255, 255);
            const double t = std::min(1.0, std::sqrt(dx * dx + dy * dy) / radius_);
            const int r = static_cast<int>(std::lround(255.0 + (hueColor.red() - 255.0) * t));
            const int gg = static_cast<int>(std::lround(255.0 + (hueColor.green() - 255.0) * t));
            const int b = static_cast<int>(std::lround(255.0 + (hueColor.blue() - 255.0) * t));
            line[x] = qRgb(r, gg, b);
        }
    }
    colorImage_ = image;
}

QPoint ColorWheel::getPoint(double degrees, double radius, const QPoint& centerPoint) {
    const double radians = degrees / DegreesPerRadian;
    return QPoint(static_cast<int>(centerPoint.x() + std::floor(radius * std::cos(radians))),
                  static_cast<int>(centerPoint.y() - std::floor(radius * std::sin(radians))));
}

void ColorWheel::drawColorPointer(QPainter& g, const QPoint& pt) {
    g.setPen(Qt::black);
    g.setBrush(Qt::NoBrush);
    g.drawRect(pt.x() - 3, pt.y() - 3, 6, 6);
}

void ColorWheel::drawBarPointer(QPainter& g, const QPoint& pt) {
    const QPolygon points({pt, QPoint(pt.x() + 7, pt.y() + 5), QPoint(pt.x() + 7, pt.y() - 5)});
    g.setPen(Qt::NoPen);
    g.setBrush(Qt::black);
    g.drawPolygon(points);
}

}  // namespace fr::ui
