// Port of QuickRoute.UI.Forms.TimeDialog ("Set start time").
#pragma once

#include "core/Foundation.h"

#include <QDialog>

class QLineEdit;

namespace fr::ui {

class TimeDialog : public QDialog {
    Q_OBJECT
public:
    explicit TimeDialog(QWidget* parent = nullptr);

    const DateTime& initialTime() const { return initialTime_; }
    void setInitialTime(const DateTime& v);

    // The entered time (UTC); falls back to the initial time when the text can't be parsed.
    DateTime time() const;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    QLineEdit* timeTextbox_ = nullptr;
    DateTime initialTime_;
};

}  // namespace fr::ui
