#include "ui/dialogs/ImageManipulator.h"

#include "core/Strings.h"

#include <QAction>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScreen>
#include <QScrollBar>
#include <QToolBar>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

namespace fr::ui {

// The drawing area of the dialog (the original painted directly on the form between the tool strip and the
// scroll bars; canvasX/canvasY are relative to this widget here).
class ImageManipulatorCanvas : public QWidget {
public:
    explicit ImageManipulatorCanvas(ImageManipulator* owner) : QWidget(owner), owner_(owner) {
        setMouseTracking(true);
        setCursor(Qt::CrossCursor);
        setAttribute(Qt::WA_OpaquePaintEvent, false);
        setMinimumSize(50, 50);
        setObjectName("canvas");
    }
    QSize sizeHint() const override { return owner_->openingCanvasSize(); }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter g(this);
        owner_->canvasPaint(g);
    }
    void resizeEvent(QResizeEvent*) override { owner_->createCanvas(); }
    void mousePressEvent(QMouseEvent* e) override { owner_->canvasMouseDown(e); }
    void mouseReleaseEvent(QMouseEvent* e) override { owner_->canvasMouseUp(e); }
    void mouseMoveEvent(QMouseEvent* e) override { owner_->canvasMouseMove(e); }
    void wheelEvent(QWheelEvent* e) override { owner_->canvasMouseWheel(e); }

private:
    ImageManipulator* owner_;
};

namespace {

// FastRoute: the original rotate buttons used embedded bitmaps; draw equivalent circular arrows.
QIcon makeRotateIcon(bool clockwise) {
    QPixmap pm(16, 16);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    QPen pen(QColor(30, 80, 160), 2.0);
    p.setPen(pen);
    const QRectF r(2.5, 3.5, 11, 11);
    // Arc from top going around 270 degrees.
    if (clockwise) {
        p.drawArc(r, 90 * 16, -270 * 16);
    } else {
        p.drawArc(r, 90 * 16, 270 * 16);
    }
    // Arrow head at the start (top center).
    QPainterPath head;
    if (clockwise) {
        head.moveTo(8.0, 0.5);
        head.lineTo(12.0, 4.0);
        head.lineTo(8.0, 7.5);
    } else {
        head.moveTo(8.0, 0.5);
        head.lineTo(4.0, 4.0);
        head.lineTo(8.0, 7.5);
    }
    head.closeSubpath();
    p.fillPath(head, QColor(30, 80, 160));
    return QIcon(pm);
}

}  // namespace

ImageManipulator::ImageManipulator(const QImage& image, QWidget* parent) : ImageManipulator(image, 1.0, 0.0, std::nullopt, parent) {}

ImageManipulator::ImageManipulator(const QImage& image, double scale, double rotationInDegrees,
                                   const std::optional<QRect>& cropRectangle, QWidget* parent)
    : QDialog(parent), originalImage_(image), scale_(scale) {
    rotation_ = static_cast<int>(std::nearbyint(rotationInDegrees / 90.0));
    transformImage();
    if (cropRectangle) {
        cropRectangleCorner1_ = QPoint(cropRectangle->x() - 1, cropRectangle->y() - 1);
        cropRectangleCorner2_ = QPoint(cropRectangle->x() + cropRectangle->width(), cropRectangle->y() + cropRectangle->height());
    } else {
        setCroppingActive(false);
    }
    initializeComponent();
    formatScaleTextboxValue();
    updateSizeInPixelsLabel();
}

void ImageManipulator::initializeComponent() {
    setWindowTitle(tr("Preprocess map image"));
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);
    setSizeGripEnabled(true);

    toolStrip_ = new QToolBar(this);
    toolStrip_->setIconSize(QSize(16, 16));
    QAction* rotateCounterclockwise = toolStrip_->addAction(makeRotateIcon(false), QString());
    rotateCounterclockwise->setToolTip(tr("Rotate counterclockwise"));
    QAction* rotateClockwise = toolStrip_->addAction(makeRotateIcon(true), QString());
    rotateClockwise->setToolTip(tr("Rotate clockwise"));
    toolStrip_->addSeparator();
    auto* sizeLabel = new QLabel(tr("&Size:"), toolStrip_);
    sizeLabel->setContentsMargins(4, 0, 4, 0);
    toolStrip_->addWidget(sizeLabel);
    scaleTextbox_ = new QLineEdit(toolStrip_);
    scaleTextbox_->setFixedWidth(72);
    sizeLabel->setBuddy(scaleTextbox_);
    toolStrip_->addWidget(scaleTextbox_);
    toolStrip_->addSeparator();
    sizeInPixelsLabel_ = new QLabel(tr("100 x 100"), toolStrip_);
    sizeInPixelsLabel_->setContentsMargins(4, 0, 4, 0);
    toolStrip_->addWidget(sizeInPixelsLabel_);

    canvas_ = new ImageManipulatorCanvas(this);
    scrollY_ = new QScrollBar(Qt::Vertical, this);
    scrollX_ = new QScrollBar(Qt::Horizontal, this);
    for (QScrollBar* s : {scrollX_, scrollY_}) {
        s->setSingleStep(32);
        s->setPageStep(100);
        s->setCursor(Qt::ArrowCursor);
    }

    ok_ = new QPushButton(tr("OK"), this);
    cancel_ = new QPushButton(tr("Cancel"), this);
    ok_->setDefault(true);

    auto* grid = new QGridLayout;
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setSpacing(0);
    grid->addWidget(canvas_, 0, 0);
    grid->addWidget(scrollY_, 0, 1);
    grid->addWidget(scrollX_, 1, 0);

    auto* buttons = new QHBoxLayout;
    buttons->setContentsMargins(12, 12, 12, 12);
    buttons->addStretch();
    buttons->addWidget(ok_);
    buttons->addWidget(cancel_);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(toolStrip_);
    layout->addLayout(grid, 1);
    layout->addLayout(buttons);

    connect(rotateCounterclockwise, &QAction::triggered, this, &ImageManipulator::rotateCounterclockwise);
    connect(rotateClockwise, &QAction::triggered, this, &ImageManipulator::rotateClockwise);
    connect(scaleTextbox_, &QLineEdit::editingFinished, this, &ImageManipulator::sizeInPercentLeave);
    connect(scrollX_, &QScrollBar::valueChanged, this, [this] { draw(); });
    connect(scrollY_, &QScrollBar::valueChanged, this, [this] { draw(); });
    connect(ok_, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancel_, &QPushButton::clicked, this, &QDialog::reject);
    scrollX_->hide();
    scrollY_->hide();
}

void ImageManipulator::showEvent(QShowEvent* e) {
    if (!opened_) {
        opened_ = true;
        resize(sizeHint());
    }
    QDialog::showEvent(e);  // centers the window
}

QSize ImageManipulator::openingCanvasSize() const {
    const QSize available = screen()->availableSize();
    const QSize map = transformedImage_.size();
    // Room for the title bar, the toolbar and the buttons.
    const QSizeF most(available.width() * 0.9, available.height() * 0.9 - 130);
    double zoom = std::min({1.0, most.width() / map.width(), most.height() / map.height()});
    if (const double longest = zoom * std::max(map.width(), map.height()); longest < 400.0) zoom *= 400.0 / longest;
    return QSize(static_cast<int>(std::lround(zoom * map.width())), static_cast<int>(std::lround(zoom * map.height()))) + QSize(2, 2);
}

QSize ImageManipulator::viewSize() const {
    return QSize(std::max(1, static_cast<int>(std::lround(zoom_ * transformedImage_.width()))),
                 std::max(1, static_cast<int>(std::lround(zoom_ * transformedImage_.height()))));
}

int ImageManipulator::closeDistance() const { return static_cast<int>(std::ceil(closeThreshold / zoom_)); }

void ImageManipulator::zoomAt(const QPoint& location, double factor) {
    const QPoint offset = location - QPoint(canvasX_ + 1, canvasY_ + 1);
    const double x = (offset.x() + scrollX_->value()) / zoom_, y = (offset.y() + scrollY_->value()) / zoom_;
    if (factor > 1.0) showingAll_ = false;
    zoom_ = std::min(4.0, zoom_ * factor);
    createCanvas();
    layout()->activate();  // the scroll bars may have come or gone
    // Keep the same place under the mouse.
    setScrollValue(scrollX_, static_cast<int>(std::lround(x * zoom_)) - (location.x() - canvasX_ - 1));
    setScrollValue(scrollY_, static_cast<int>(std::lround(y * zoom_)) - (location.y() - canvasY_ - 1));
}

QImage ImageManipulator::manipulatedImage() const {
    const QRect srcRect = imageCropRectangle().value_or(QRect(0, 0, transformedImage_.width(), transformedImage_.height()));
    QImage bitmap(srcRect.width(), srcRect.height(), QImage::Format_ARGB32_Premultiplied);
    bitmap.fill(Qt::transparent);
    QPainter g(&bitmap);
    g.drawImage(QPoint(0, 0), transformedImage_, srcRect);
    return bitmap;
}

std::optional<QRect> ImageManipulator::imageCropRectangle() const {
    if (!croppingActive()) return std::nullopt;
    QPoint c = cropRectangleCorner1_;
    c += QPoint(1, 1);
    return getRectangleFromCorners(c, cropRectangleCorner2_);
}

GeneralMatrix ImageManipulator::transformation() const {
    const bool sideways = rotation_ % 2 == 1;
    const double w = sideways ? transformedImage_.height() : transformedImage_.width();  // scaled, not rotated
    const double h = sideways ? transformedImage_.width() : transformedImage_.height();
    const double sx = w / originalImage_.width(), sy = h / originalImage_.height();
    const QPoint crop = imageCropRectangle().value_or(QRect()).topLeft();
    const double x = crop.x(), y = crop.y();
    switch (rotation_ % 4) {
        case 1: return GeneralMatrix({{0, -sy, h - x}, {sx, 0, -y}, {0, 0, 1}});
        case 2: return GeneralMatrix({{-sx, 0, w - x}, {0, -sy, h - y}, {0, 0, 1}});
        case 3: return GeneralMatrix({{0, sy, -x}, {-sx, 0, w - y}, {0, 0, 1}});
        default: return GeneralMatrix({{sx, 0, -x}, {0, sy, -y}, {0, 0, 1}});
    }
}

bool ImageManipulator::croppingActive() const {
    if (cropRectangleCorner1_.x() == -1 && cropRectangleCorner1_.y() == -1 && cropRectangleCorner2_.x() == transformedImage_.width()) {
        return cropRectangleCorner2_.y() != transformedImage_.height();
    }
    return true;
}

void ImageManipulator::setCroppingActive(bool value) {
    if (!value) {
        cropRectangleCorner1_ = QPoint(-1, -1);
        cropRectangleCorner2_ = QPoint(transformedImage_.width(), transformedImage_.height());
    }
}

int ImageManipulator::cropWidth() const {
    return std::max(0, std::abs(cropRectangleCorner2_.x() - cropRectangleCorner1_.x()) - 1);
}

int ImageManipulator::cropHeight() const {
    return std::max(0, std::abs(cropRectangleCorner2_.y() - cropRectangleCorner1_.y()) - 1);
}

void ImageManipulator::setScrollValue(QScrollBar* bar, int value) { bar->setValue(value); }

void ImageManipulator::canvasMouseDown(QMouseEvent* e) {
    const QPoint location = e->position().toPoint();
    const QPoint imageLocation = toImageLocation(location);
    if (e->button() == Qt::LeftButton) {
        const std::vector<CroppingBorder> closeCroppingBorders = getCloseCroppingBorders(imageLocation);
        if (!closeCroppingBorders.empty()) {
            mouseDownMode_ = MouseDownMode::ResizeCropping;
            croppingBordersToChange_ = closeCroppingBorders;
        } else if (isInsideCroppingRectangle(location)) {
            mouseDownMode_ = MouseDownMode::MoveCropping;
            moveCroppingOrigo_ = imageLocation;
            moveCroppingCorner1_ = cropRectangleCorner1_;
            moveCroppingCorner2_ = cropRectangleCorner2_;
        } else {
            mouseDownMode_ = MouseDownMode::CreateCropping;
            cropRectangleCorner1_ = imageLocation;
            cropRectangleCorner2_ = imageLocation;
        }
        canvas_->setCursor(getCursorFromMouseLocation(location, closeCroppingBorders));
        updateSizeInPixelsLabel();
    } else if (e->button() == Qt::RightButton) {
        mouseDownMode_ = MouseDownMode::ScrollImage;
        scrollImageOrigo_ = location;
        scrollImageOriginalScrollValue_ = QPoint(scrollX_->value(), scrollY_->value());
        canvas_->setCursor(Qt::PointingHandCursor);
    }
}

void ImageManipulator::canvasMouseUp(QMouseEvent* e) {
    const QPoint location = e->position().toPoint();
    if (e->button() == Qt::LeftButton) {
        updateCornerLocation(location);
        normalizeCropRectangle();
        if (cropRectangleCorner1_.x() >= cropRectangleCorner2_.x() - 1 || cropRectangleCorner1_.y() >= cropRectangleCorner2_.y() - 1) {
            setCroppingActive(false);
        }
        updateSizeInPixelsLabel();
    } else if (e->button() == Qt::RightButton) {
        const std::vector<CroppingBorder> closeCroppingBorders = getCloseCroppingBorders(toImageLocation(location));
        canvas_->setCursor(getCursorFromMouseLocation(location, closeCroppingBorders));
    }
    mouseDownMode_.reset();
    draw();
}

void ImageManipulator::canvasMouseMove(QMouseEvent* e) {
    const QPoint location = e->position().toPoint();
    if (mouseDownMode_) {
        switch (*mouseDownMode_) {
            case MouseDownMode::CreateCropping:
            case MouseDownMode::ResizeCropping:
            case MouseDownMode::MoveCropping:
                updateCornerLocation(location);
                if (!isInsideCanvas(location)) {
                    int x = scrollX_->value();
                    int y = scrollY_->value();
                    if (location.x() < canvasX_) x -= scrollX_->singleStep();
                    if (location.y() < canvasY_) y -= scrollY_->singleStep();
                    if (location.x() > canvasX_ + canvasWidth_) x += scrollX_->singleStep();
                    if (location.y() > canvasY_ + canvasHeight_) y += scrollY_->singleStep();
                    setScrollValue(scrollX_, std::min(scrollXMaximum() - scrollXLargeChange_, std::max(0, x)));
                    setScrollValue(scrollY_, std::min(scrollYMaximum() - scrollYLargeChange_, std::max(0, y)));
                }
                updateSizeInPixelsLabel();
                break;
            case MouseDownMode::ScrollImage: {
                const int x = scrollImageOriginalScrollValue_.x() + scrollImageOrigo_.x() - location.x();
                const int y = scrollImageOriginalScrollValue_.y() + scrollImageOrigo_.y() - location.y();
                setScrollValue(scrollX_, std::min(std::max(x, 0), scrollXMaximum() - scrollXLargeChange_));
                setScrollValue(scrollY_, std::min(std::max(y, 0), scrollYMaximum() - scrollYLargeChange_));
                break;
            }
        }
        draw();
    } else {
        const std::vector<CroppingBorder> closeCroppingBorders = getCloseCroppingBorders(toImageLocation(location));
        canvas_->setCursor(getCursorFromMouseLocation(location, closeCroppingBorders));
    }
}

void ImageManipulator::canvasMouseWheel(QWheelEvent* e) {
    const QPoint location = e->position().toPoint();
    if (!isInsideCanvas(location)) return;
    const int num = e->angleDelta().y() / 120;
    if (e->modifiers() & Qt::ControlModifier) {
        changeScale(scale_ + num * 0.1);
    } else if (!(e->modifiers() & Qt::ShiftModifier)) {
        zoomAt(location, std::pow(1.25, e->angleDelta().y() / 120.0));
    } else if (scrollX_->isEnabled()) {
        setScrollValue(scrollX_, std::max(0, std::min(scrollXMaximum() - scrollXLargeChange_, scrollX_->value() - num * scrollX_->singleStep())));
    }
    e->accept();
}

void ImageManipulator::sizeInPercentLeave() {
    QString s = scaleTextbox_->text().replace("%", "").trimmed();
    bool ok = false;
    double result = QLocale().toDouble(s, &ok);
    if (!ok) result = QLocale::c().toDouble(s, &ok);
    if (ok) changeScale(result / 100.0);
    formatScaleTextboxValue();
}

void ImageManipulator::rotateCounterclockwise() {
    changeRotation((rotation_ + 3) % 4);
    transformImage();
    createCanvas();
    draw();
}

void ImageManipulator::rotateClockwise() {
    changeRotation((rotation_ + 1) % 4);
    transformImage();
    createCanvas();
    draw();
}

void ImageManipulator::transformImage() {
    viewImage_ = QImage();
    const int w = static_cast<int>(scale_ * originalImage_.width());
    const int h = static_cast<int>(scale_ * originalImage_.height());
    QImage scaled(std::max(w, 1), std::max(h, 1), QImage::Format_ARGB32_Premultiplied);
    scaled.fill(Qt::transparent);
    {
        QPainter g(&scaled);
        g.setRenderHint(QPainter::SmoothPixmapTransform);
        g.drawImage(QRect(0, 0, w, h), originalImage_, originalImage_.rect());
    }
    switch (rotation_ % 4) {
        case 1: transformedImage_ = scaled.transformed(QTransform().rotate(90)); break;
        case 2: transformedImage_ = scaled.transformed(QTransform().rotate(180)); break;
        case 3: transformedImage_ = scaled.transformed(QTransform().rotate(270)); break;
        default: transformedImage_ = scaled; break;
    }
}

void ImageManipulator::createCanvas() {
    if (!canvas_) return;
    const double all = std::min({1.0, (canvas_->width() - 2.0) / transformedImage_.width(), (canvas_->height() - 2.0) / transformedImage_.height()});
    showingAll_ = showingAll_ || zoom_ <= all;
    if (showingAll_) zoom_ = all;
    scrollX_->setVisible(!showingAll_);
    scrollY_->setVisible(!showingAll_);
    const QSize view = viewSize();
    canvasWidth_ = std::min(std::max(canvas_->width(), 0), view.width() + 2);
    canvasHeight_ = std::min(std::max(canvas_->height(), 0), view.height() + 2);
    canvasX_ = std::max(0, (canvas_->width() - canvasWidth_) / 2);
    canvasY_ = std::max(0, (canvas_->height() - canvasHeight_) / 2);
    scrollX_->setEnabled(canvasWidth_ - 2 < view.width());
    scrollY_->setEnabled(canvasHeight_ - 2 < view.height());
    scrollXLargeChange_ = std::max(1, canvasWidth_ - 2);
    scrollYLargeChange_ = std::max(1, canvasHeight_ - 2);
    const QSignalBlocker bx(scrollX_), by(scrollY_);
    scrollX_->setRange(0, std::max(0, scrollXMaximum() - scrollXLargeChange_));
    scrollY_->setRange(0, std::max(0, scrollYMaximum() - scrollYLargeChange_));
    scrollX_->setPageStep(scrollXLargeChange_);
    scrollY_->setPageStep(scrollYLargeChange_);
    scrollX_->setSingleStep(32);
    scrollY_->setSingleStep(32);
    if (!scrollX_->isEnabled()) scrollX_->setValue(0);
    if (!scrollY_->isEnabled()) scrollY_->setValue(0);
    canvas_->update();
}

void ImageManipulator::draw() {
    if (canvas_) canvas_->update();
}

void ImageManipulator::canvasPaint(QPainter& g) {
    g.fillRect(canvas_->rect(), palette().window());
    if (canvasWidth_ <= 0 || canvasHeight_ <= 0) return;
    g.translate(canvasX_, canvasY_);
    g.setClipRect(QRect(0, 0, canvasWidth_, canvasHeight_));
    const QSize view = viewSize();
    const QRect destRect(1, 1, std::min(view.width(), canvasWidth_ - 2), std::min(view.height(), canvasHeight_ - 2));
    if (destRect.width() > 0 && destRect.height() > 0) {
        // A reduced map is resampled once, in screen pixels, so that thin lines stay visible.
        const QSize pixels = view * canvas_->devicePixelRatioF();
        const bool reduced = pixels.width() < transformedImage_.width() && pixels.height() < transformedImage_.height();
        if (reduced && viewImage_.size() != pixels) viewImage_ = transformedImage_.scaled(pixels, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        const QImage& image = reduced ? viewImage_ : transformedImage_;
        const double sx = static_cast<double>(image.width()) / view.width(), sy = static_cast<double>(image.height()) / view.height();
        g.drawImage(QRectF(destRect), image, QRectF(scrollX_->value() * sx, scrollY_->value() * sy, destRect.width() * sx, destRect.height() * sy));
    }
    const QColor border(Qt::black);
    g.fillRect(QRect(0, 0, canvasWidth_, 1), border);
    g.fillRect(QRect(0, 0, 1, canvasHeight_), border);
    g.fillRect(QRect(canvasWidth_ - 1, 0, 1, canvasHeight_), border);
    g.fillRect(QRect(0, canvasHeight_ - 1, canvasWidth_, 1), border);
    if (croppingActive()) {
        // The corners are the map pixels just outside the rectangle.
        const QRect crop = getRectangleFromCorners(cropRectangleCorner1_, cropRectangleCorner2_);
        const int left = static_cast<int>(std::lround((crop.x() + 1) * zoom_)) - scrollX_->value();
        const int top = static_cast<int>(std::lround((crop.y() + 1) * zoom_)) - scrollY_->value();
        const int right = static_cast<int>(std::lround((crop.x() + crop.width()) * zoom_)) - scrollX_->value() + 1;
        const int bottom = static_cast<int>(std::lround((crop.y() + crop.height()) * zoom_)) - scrollY_->value() + 1;
        const QRect r(left, top, right - left, bottom - top);
        g.setPen(QPen(Qt::red, 1));
        g.setBrush(Qt::NoBrush);
        g.drawRect(r);
        const QColor cropBrush = QColor(0, 0, 0, 128);
        auto fill = [&](int x, int y, int w, int h) {
            if (w > 0 && h > 0) g.fillRect(QRect(x, y, w, h), cropBrush);
        };
        fill(1, 1, canvasWidth_ - 2, top - 1);
        fill(1, bottom + 1, canvasWidth_ - 2, canvasHeight_ - bottom - 1);
        fill(1, top, left - 1, r.height() + 1);
        fill(right + 1, top, canvasWidth_ - 1 - right - 1, r.height() + 1);
    }
}

void ImageManipulator::changeScale(double newScale) {
    newScale = std::min(1.0, std::max(0.1, newScale));
    const double oldScale = scale_;
    const double ratio = newScale / oldScale;
    scale_ = newScale;
    formatScaleTextboxValue();
    if (ratio != 1.0) {
        const bool x1AtEdge = cropRectangleCorner1_.x() == -1;
        const bool x2AtEdge = cropRectangleCorner2_.x() == transformedImage_.width();
        const bool y1AtEdge = cropRectangleCorner1_.y() == -1;
        const bool y2AtEdge = cropRectangleCorner2_.y() == transformedImage_.height();
        cropRectangleCorner1_ = QPoint(static_cast<int>(ratio * cropRectangleCorner1_.x()), static_cast<int>(ratio * cropRectangleCorner1_.y()));
        cropRectangleCorner2_ = QPoint(static_cast<int>(ratio * cropRectangleCorner2_.x()), static_cast<int>(ratio * cropRectangleCorner2_.y()));
        transformImage();
        // FastRoute: the original used the size of the unrotated image, which cropped a turned map.
        if (x1AtEdge) cropRectangleCorner1_.setX(-1);
        if (x2AtEdge) cropRectangleCorner2_.setX(transformedImage_.width());
        if (y1AtEdge) cropRectangleCorner1_.setY(-1);
        if (y2AtEdge) cropRectangleCorner2_.setY(transformedImage_.height());
        updateSizeInPixelsLabel();
        createCanvas();
        draw();
    }
}

void ImageManipulator::changeRotation(int newRotation) {
    const int oldRotation = rotation_;
    rotation_ = newRotation;
    const int delta = (newRotation - oldRotation + 4) % 4;
    const QPoint p1 = cropRectangleCorner1_;
    const QPoint p2 = cropRectangleCorner2_;
    const int maxX = transformedImage_.width() - 1;
    const int maxY = transformedImage_.height() - 1;
    switch (delta) {
        case 1:
            cropRectangleCorner1_ = QPoint(maxY - p1.y(), p1.x());
            cropRectangleCorner2_ = QPoint(maxY - p2.y(), p2.x());
            break;
        case 2:
            cropRectangleCorner1_ = QPoint(maxX - p1.x(), maxY - p1.y());
            cropRectangleCorner2_ = QPoint(maxX - p2.x(), maxY - p2.y());
            break;
        case 3:
            cropRectangleCorner1_ = QPoint(p1.y(), maxX - p1.x());
            cropRectangleCorner2_ = QPoint(p2.y(), maxX - p2.x());
            break;
        default: break;
    }
    normalizeCropRectangle();
    updateSizeInPixelsLabel();
    transformImage();
    createCanvas();
    draw();
}

void ImageManipulator::updateCornerLocation(const QPoint& location) {
    if (!mouseDownMode_) return;
    const QPoint point = toImageLocation(location);
    auto contains = [this](CroppingBorder b) {
        return std::find(croppingBordersToChange_.begin(), croppingBordersToChange_.end(), b) != croppingBordersToChange_.end();
    };
    switch (*mouseDownMode_) {
        case MouseDownMode::CreateCropping: cropRectangleCorner2_ = point; break;
        case MouseDownMode::ResizeCropping:
            if (contains(CroppingBorder::X1)) cropRectangleCorner1_.setX(point.x());
            if (contains(CroppingBorder::X2)) cropRectangleCorner2_.setX(point.x());
            if (contains(CroppingBorder::Y1)) cropRectangleCorner1_.setY(point.y());
            if (contains(CroppingBorder::Y2)) cropRectangleCorner2_.setY(point.y());
            break;
        case MouseDownMode::MoveCropping: {
            QPoint p(point.x() - moveCroppingOrigo_.x(), point.y() - moveCroppingOrigo_.y());
            if (moveCroppingCorner1_.x() + p.x() < -1) p.setX(-moveCroppingCorner1_.x() - 1);
            if (moveCroppingCorner2_.x() + p.x() > transformedImage_.width()) p.setX(transformedImage_.width() - moveCroppingCorner2_.x());
            if (moveCroppingCorner1_.y() + p.y() < -1) p.setY(-moveCroppingCorner1_.y() - 1);
            if (moveCroppingCorner2_.y() + p.y() > transformedImage_.height()) p.setY(transformedImage_.height() - moveCroppingCorner2_.y());
            cropRectangleCorner1_ = moveCroppingCorner1_ + p;
            cropRectangleCorner2_ = moveCroppingCorner2_ + p;
            break;
        }
        default: break;
    }
}

Qt::CursorShape ImageManipulator::getCursorFromMouseLocation(const QPoint& location, const std::vector<CroppingBorder>& closeBorders) const {
    if (!isInsideCanvas(location)) return Qt::ArrowCursor;
    auto has = [&](CroppingBorder b) { return std::find(closeBorders.begin(), closeBorders.end(), b) != closeBorders.end(); };
    if (!closeBorders.empty()) {
        if ((has(CroppingBorder::X1) && has(CroppingBorder::Y1)) || (has(CroppingBorder::X2) && has(CroppingBorder::Y2))) return Qt::SizeFDiagCursor;
        if ((has(CroppingBorder::X1) && has(CroppingBorder::Y2)) || (has(CroppingBorder::X2) && has(CroppingBorder::Y1))) return Qt::SizeBDiagCursor;
        if (has(CroppingBorder::X1) || has(CroppingBorder::X2)) return Qt::SizeHorCursor;
        return Qt::SizeVerCursor;
    }
    if (isInsideCroppingRectangle(location)) return Qt::SizeAllCursor;
    return Qt::CrossCursor;
}

bool ImageManipulator::isInsideCanvas(const QPoint& location) const {
    return location.x() >= canvasX_ && location.y() >= canvasY_ && location.x() <= canvasX_ + canvasWidth_ &&
           location.y() <= canvasY_ + canvasHeight_;
}

bool ImageManipulator::isInsideCroppingRectangle(const QPoint& location) const {
    if (!croppingActive()) return false;
    const QPoint p = toImageLocation(location);
    return p.x() > cropRectangleCorner1_.x() && p.y() > cropRectangleCorner1_.y() && p.x() < cropRectangleCorner2_.x() &&
           p.y() < cropRectangleCorner2_.y();
}

std::vector<ImageManipulator::CroppingBorder> ImageManipulator::getCloseCroppingBorders(const QPoint& imageLocation) const {
    std::vector<CroppingBorder> list;
    const int closeThreshold = closeDistance();  // in map pixels
    const int dx1 = std::abs(imageLocation.x() - cropRectangleCorner1_.x());
    const int dx2 = std::abs(imageLocation.x() - cropRectangleCorner2_.x());
    const int dy1 = std::abs(imageLocation.y() - cropRectangleCorner1_.y());
    const int dy2 = std::abs(imageLocation.y() - cropRectangleCorner2_.y());
    if (cropRectangleCorner1_.y() - imageLocation.y() <= closeThreshold && imageLocation.y() - cropRectangleCorner2_.y() <= closeThreshold) {
        if (dx1 < closeThreshold && dx1 <= dx2) list.push_back(CroppingBorder::X1);
        else if (dx2 < closeThreshold) list.push_back(CroppingBorder::X2);
    }
    if (cropRectangleCorner1_.x() - imageLocation.x() <= closeThreshold && imageLocation.x() - cropRectangleCorner2_.x() <= closeThreshold) {
        if (dy1 < closeThreshold && dy1 <= dy2) list.push_back(CroppingBorder::Y1);
        else if (dy2 < closeThreshold) list.push_back(CroppingBorder::Y2);
    }
    return list;
}

QRect ImageManipulator::getRectangleFromCorners(const QPoint& c1, const QPoint& c2) {
    const QPoint a(std::min(c1.x(), c2.x()), std::min(c1.y(), c2.y()));
    const QPoint b(std::max(c1.x(), c2.x()), std::max(c1.y(), c2.y()));
    return QRect(a.x(), a.y(), b.x() - a.x(), b.y() - a.y());
}

QPoint ImageManipulator::toImageLocation(const QPoint& formLocation) const {
    const int x = static_cast<int>(std::floor((formLocation.x() - canvasX_ - 1 + scrollX_->value()) / zoom_));
    const int y = static_cast<int>(std::floor((formLocation.y() - canvasY_ - 1 + scrollY_->value()) / zoom_));
    return QPoint(std::min(std::max(-1, x), transformedImage_.width()), std::min(std::max(-1, y), transformedImage_.height()));
}

void ImageManipulator::normalizeCropRectangle() {
    const QRect r = getRectangleFromCorners(cropRectangleCorner1_, cropRectangleCorner2_);
    cropRectangleCorner1_ = QPoint(r.x(), r.y());
    cropRectangleCorner2_ = QPoint(r.x() + r.width(), r.y() + r.height());
}

void ImageManipulator::formatScaleTextboxValue() {
    // .NET "{0:p0}" (e.g. "100 %").
    scaleTextbox_->setText(QLocale().toString(static_cast<qlonglong>(std::nearbyint(scale_ * 100.0))) + " %");
}

void ImageManipulator::updateSizeInPixelsLabel() {
    sizeInPixelsLabel_->setText(QString("%1 x %2 %3").arg(cropWidth()).arg(cropHeight()).arg(Strings::Pixels()));
}

}  // namespace fr::ui
