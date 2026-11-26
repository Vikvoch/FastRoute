// Port of QuickRoute.Controls.Forms.RouteCutForm ("Crop route").
#pragma once

#include "core/CutType.h"
#include "core/Foundation.h"

#include <QDialog>

class QLabel;
class QLineEdit;
class QPushButton;
class QRadioButton;

namespace fr::ui {

class RouteCutForm : public QDialog {
    Q_OBJECT
public:
    explicit RouteCutForm(QWidget* parent = nullptr);

    const DateTime& initialTime() const { return initialTime_; }
    void setInitialTime(const DateTime& v);

    // The entered time (UTC). Falls back to the initial time when the text can't be parsed.
    DateTime time() const;

    CutType cutType() const;
    void setCutType(CutType v);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    QLabel* timeLabel_ = nullptr;
    QLineEdit* timeTextbox_ = nullptr;
    QRadioButton* cutBefore_ = nullptr;
    QRadioButton* cutAfter_ = nullptr;
    QPushButton* ok_ = nullptr;
    QPushButton* cancel_ = nullptr;
    DateTime initialTime_;
};

}  // namespace fr::ui
