// Port of QuickRoute.BusinessEntities.Forms.ExportImageSizeAndQualitySelector.
#pragma once

#include "ui/dialogs/ExportImageSizeSelector.h"

#include <QDialog>
#include <QSize>

class QComboBox;
class QLabel;
class QPushButton;

namespace fr::ui {

class ExportImageSizeAndQualitySelector : public QDialog {
    Q_OBJECT
public:
    explicit ExportImageSizeAndQualitySelector(QWidget* parent = nullptr);

    const SizeCalculatorDelegate& sizeCalculator() const { return sizeCalculator_; }
    void setSizeCalculator(const SizeCalculatorDelegate& v);

    // Clamped to [0.5, 2.0]; 1.0 = 100 %.
    double percentualImageSize() const;
    void setPercentualImageSize(double v);

    QSize imageSize() const;

    // JPEG quality, clamped to [0.1, 1.0] (default 0.8).
    double imageQuality() const;
    void setImageQuality(double v);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void calculateSize();

    QLabel* sizeLabel_ = nullptr;
    QComboBox* percentualSizeComboBox_ = nullptr;
    QLabel* sizeInPixels_ = nullptr;
    QLabel* imageQualityLabel_ = nullptr;
    QComboBox* imageQualityComboBox_ = nullptr;
    QPushButton* ok_ = nullptr;
    QPushButton* cancel_ = nullptr;
    SizeCalculatorDelegate sizeCalculator_;
};

}  // namespace fr::ui
