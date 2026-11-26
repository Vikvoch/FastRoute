#include "ui/dialogs/TimeDialog.h"

#include "ui/dialogs/LapTimeForm.h"

#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

namespace fr::ui {

TimeDialog::TimeDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("Set start time"));
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

    auto* timeLabel = new QLabel(tr("&Start time:"), this);
    timeTextbox_ = new QLineEdit(this);
    timeTextbox_->setMinimumWidth(156);
    timeLabel->setBuddy(timeTextbox_);
    timeTextbox_->installEventFilter(this);

    auto* ok = new QPushButton(tr("OK"), this);
    auto* cancel = new QPushButton(tr("Cancel"), this);
    ok->setDefault(true);
    connect(ok, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);

    auto* buttons = new QHBoxLayout();
    buttons->addWidget(ok);
    buttons->addWidget(cancel);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 9, 12, 12);
    layout->addWidget(timeLabel);
    layout->addWidget(timeTextbox_);
    layout->addSpacing(4);
    layout->addLayout(buttons);
    layout->setSizeConstraint(QLayout::SetFixedSize);  // FormBorderStyle.FixedDialog
}

void TimeDialog::setInitialTime(const DateTime& v) {
    initialTime_ = v;
    timeTextbox_->setText(LapTimeForm::formatTime(initialTime_.toLocalTime(), false));
}

DateTime TimeDialog::time() const { return LapTimeForm::parseTime(timeTextbox_->text(), initialTime_); }

bool TimeDialog::eventFilter(QObject* watched, QEvent* event) {
    if (watched == timeTextbox_) {
        if (event->type() == QEvent::FocusIn) {
            QTimer::singleShot(0, timeTextbox_, &QLineEdit::selectAll);
        } else if (event->type() == QEvent::FocusOut) {
            const DateTime t = time();
            timeTextbox_->setText(LapTimeForm::formatTime(t.toLocalTime(), t.date() != initialTime_.date()));
        }
    }
    return QDialog::eventFilter(watched, event);
}

}  // namespace fr::ui
