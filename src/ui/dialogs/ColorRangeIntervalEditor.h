// Port of QuickRoute.UI.Forms.ColorRangeIntervalEditor ("Interval").
#pragma once

#include "core/Fwd.h"

#include <QDialog>

class QLineEdit;

namespace fr::ui {

class ColorRangeIntervalEditor : public QDialog {
    Q_OBJECT
public:
    ColorRangeIntervalEditor(const numeric::NumericConverterPtr& numericConverter, double intervalStart, double intervalEnd,
                             QWidget* parent = nullptr);

    const numeric::NumericConverterPtr& numericConverter() const { return numericConverter_; }
    void setNumericConverter(const numeric::NumericConverterPtr& value);
    double intervalStart() const { return intervalStart_; }
    void setIntervalStart(double value);  // min(value, intervalEnd)
    double intervalEnd() const { return intervalEnd_; }
    void setIntervalEnd(double value);    // max(value, intervalStart)

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void updateUI();

    numeric::NumericConverterPtr numericConverter_;
    double intervalStart_ = 0.0;
    double intervalEnd_ = 0.0;
    QLineEdit* intervalStartTextbox_ = nullptr;
    QLineEdit* intervalEndTextbox_ = nullptr;
};

}  // namespace fr::ui
