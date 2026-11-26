// Port of QuickRoute.UI.Forms.GradientEditor ("Gradient editor").
#pragma once

#include "core/Fwd.h"

#include <QDialog>
#include <QRect>
#include <QSize>

#include <vector>

class QLineEdit;
class QPushButton;

namespace fr::ui {

class GradientListBox;

class GradientEditor : public QDialog {
    Q_OBJECT
public:
    explicit GradientEditor(QWidget* parent = nullptr);

    // Selected gradient (nullptr if none). The setter selects the item that equals (by value) the given gradient.
    GradientPtr currentGradient() const;
    void setCurrentGradient(const GradientPtr& value);

    // The edited list; gradients are edited in place (the pointers passed in are modified).
    const std::vector<GradientPtr>& gradients() const { return gradients_; }
    void setGradients(const std::vector<GradientPtr>& value);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void showEvent(QShowEvent* e) override;

private:
    void createGradientRectangle();
    void paintGradientPanel();
    void drawColorEntryMarkers(QPainter& g);
    static void drawColorEntryMarker(QPainter& g, const QPoint& point, const QSize& size, const QColor& color, const QColor& borderColor);
    void refreshGradientList();
    GradientColorEntryPtr getGradientColorEntryFromLocation(int x) const;
    double getColorEntryLocationFromX(int x) const;
    QString createUniqueGradientName(const QString& name) const;

    void gradientPanelMouseMove(int x);
    void gradientPanelMouseDown(int x, Qt::MouseButton button);
    void gradientPanelMouseUp();
    void gradientPanelMouseLeave();
    void gradientPanelMouseDoubleClick(int x);
    void gradientListSelectedIndexChanged();
    void gradientNameTextboxTextChanged();
    void addGradientClicked();
    void deleteGradientClicked();

    GradientListBox* gradientList_ = nullptr;
    QPushButton* addGradient_ = nullptr;
    QPushButton* deleteGradient_ = nullptr;
    QLineEdit* gradientNameTextbox_ = nullptr;
    QWidget* gradientPanel_ = nullptr;

    // Padding(left 6, top 1, right 6, bottom 17)
    static constexpr int PaddingLeft = 6, PaddingTop = 1, PaddingRight = 6, PaddingBottom = 17;
    const QSize colorEntryMarkerSize_ = QSize(11, 16);
    QRect gradientRectangle_;
    GradientColorEntryPtr activeGradientColorEntry_;
    bool draggingGradientColorEntryNow_ = false;
    std::vector<GradientPtr> gradients_;
};

}  // namespace fr::ui
