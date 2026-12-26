// Port of QuickRoute.UI.Forms.ImageManipulator ("Preprocess map image"): scale, rotate in 90 degree steps and
// crop a map image before creating a document. FastRoute also opens it for the map of the open document.
#pragma once

#include "core/GeneralMatrix.h"

#include <QDialog>
#include <QImage>
#include <QPoint>
#include <QRect>

#include <optional>
#include <vector>

class QLabel;
class QLineEdit;
class QPushButton;
class QScrollBar;
class QToolBar;
class QMouseEvent;
class QWheelEvent;

namespace fr::ui {

class ImageManipulatorCanvas;

class ImageManipulator : public QDialog {
    Q_OBJECT

public:
    explicit ImageManipulator(const QImage& image, QWidget* parent = nullptr);
    // cropRectangle: .NET Rectangle semantics (x, y, width, height), in transformed (scaled + rotated) image pixels.
    ImageManipulator(const QImage& image, double scale, double rotationInDegrees, const std::optional<QRect>& cropRectangle,
                     QWidget* parent = nullptr);

    const QImage& originalImage() const { return originalImage_; }
    const QImage& transformedImage() const { return transformedImage_; }
    // The transformed image cropped to imageCropRectangle().
    QImage manipulatedImage() const;
    double imageRotationInDegrees() const { return 90.0 * rotation_; }
    double imageScale() const { return scale_; }
    std::optional<QRect> imageCropRectangle() const;
    // FastRoute: takes locations in originalImage() to manipulatedImage() (3 x 3).
    GeneralMatrix transformation() const;
    bool isManipulated() const { return scale_ != 1.0 || rotation_ != 0 || imageCropRectangle().has_value(); }

    // FastRoute: programmatic equivalents of the toolbar actions (used by tests).
    void rotateClockwise();
    void rotateCounterclockwise();
    void changeScale(double newScale);
    // FastRoute: screen pixels per map pixel. The whole map is shown until the user zooms in with the wheel.
    double viewZoom() const { return zoom_; }

protected:
    void showEvent(QShowEvent* e) override;

private:
    friend class ImageManipulatorCanvas;
    enum class CroppingBorder { X1, X2, Y1, Y2 };
    enum class MouseDownMode { CreateCropping, ResizeCropping, MoveCropping, ScrollImage };

    void initializeComponent();
    bool croppingActive() const;
    void setCroppingActive(bool value);
    int cropWidth() const;
    int cropHeight() const;

    void canvasMouseDown(QMouseEvent* e);
    void canvasMouseUp(QMouseEvent* e);
    void canvasMouseMove(QMouseEvent* e);
    void canvasMouseWheel(QWheelEvent* e);
    void canvasPaint(QPainter& g);
    void sizeInPercentLeave();

    void transformImage();
    void createCanvas();
    // The size of the map area when the window opens: the shape of the map, as large as the screen allows.
    QSize openingCanvasSize() const;
    void zoomAt(const QPoint& location, double factor);
    QSize viewSize() const;
    int closeDistance() const;
    void draw();
    void changeRotation(int newRotation);
    void updateCornerLocation(const QPoint& location);
    Qt::CursorShape getCursorFromMouseLocation(const QPoint& location, const std::vector<CroppingBorder>& closeBorders) const;
    bool isInsideCanvas(const QPoint& location) const;
    bool isInsideCroppingRectangle(const QPoint& location) const;
    std::vector<CroppingBorder> getCloseCroppingBorders(const QPoint& imageLocation) const;
    static QRect getRectangleFromCorners(const QPoint& c1, const QPoint& c2);
    QPoint toImageLocation(const QPoint& formLocation) const;
    void normalizeCropRectangle();
    void formatScaleTextboxValue();
    void updateSizeInPixelsLabel();

    // WinForms scroll bar semantics on top of QScrollBar.
    int scrollXMaximum() const { return viewSize().width(); }
    int scrollYMaximum() const { return viewSize().height(); }
    void setScrollValue(QScrollBar* bar, int value);

    static constexpr int closeThreshold = 12;

    QToolBar* toolStrip_ = nullptr;
    QLineEdit* scaleTextbox_ = nullptr;
    QLabel* sizeInPixelsLabel_ = nullptr;
    ImageManipulatorCanvas* canvas_ = nullptr;
    QScrollBar* scrollX_ = nullptr;
    QScrollBar* scrollY_ = nullptr;
    QPushButton* ok_ = nullptr;
    QPushButton* cancel_ = nullptr;

    QImage originalImage_;
    QImage transformedImage_;
    double scale_ = 1.0;
    double zoom_ = 1.0;
    bool showingAll_ = true;
    bool opened_ = false;
    QImage viewImage_;  // transformedImage_ reduced to the zoom, made when painting
    int rotation_ = 0;
    QPoint cropRectangleCorner1_;
    QPoint cropRectangleCorner2_;
    int canvasWidth_ = 0;
    int canvasHeight_ = 0;
    int canvasX_ = 0;
    int canvasY_ = 0;
    int scrollXLargeChange_ = 100;
    int scrollYLargeChange_ = 100;
    std::optional<MouseDownMode> mouseDownMode_;
    std::vector<CroppingBorder> croppingBordersToChange_;
    QPoint moveCroppingOrigo_;
    QPoint moveCroppingCorner1_;
    QPoint moveCroppingCorner2_;
    QPoint scrollImageOrigo_;
    QPoint scrollImageOriginalScrollValue_;
};

}  // namespace fr::ui
