// Port of QuickRoute.BusinessEntities.Forms.ExportImageSizeSelector.
#pragma once

#include <QDialog>
#include <QSize>

#include <functional>
#include <optional>

class QComboBox;
class QLabel;
class QPushButton;

namespace fr::ui {

// C# delegate Size SizeCalculatorDelegate(double percentualSize) (QuickRoute.BusinessEntities).
using SizeCalculatorDelegate = std::function<QSize(double percentualSize)>;

class ExportImageSizeSelector : public QDialog {
    Q_OBJECT
public:
    explicit ExportImageSizeSelector(QWidget* parent = nullptr);

    const SizeCalculatorDelegate& sizeCalculator() const { return sizeCalculator_; }
    void setSizeCalculator(const SizeCalculatorDelegate& v);

    // Clamped to [0.5, 2.0]; 1.0 = 100 %.
    double percentualImageSize() const;
    void setPercentualImageSize(double v);

    // Size returned by the size calculator for the current percentual size (empty if no calculator).
    QSize imageSize() const;

    // .NET "{0:p0}" formatting / lenient parsing used by the image size selectors ("100 %").
    static QString formatPercent(double value);
    static std::optional<double> parsePercent(const QString& text);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void calculateSize();

    QLabel* sizeLabel_ = nullptr;
    QComboBox* percentualSizeComboBox_ = nullptr;
    QLabel* sizeInPixels_ = nullptr;
    QPushButton* ok_ = nullptr;
    QPushButton* cancel_ = nullptr;
    SizeCalculatorDelegate sizeCalculator_;
};

}  // namespace fr::ui
