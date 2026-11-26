#include "ui/dialogs/RouteCutForm.h"

#include "ui/dialogs/LapTimeForm.h"

#include <QButtonGroup>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QTimer>
#include <QVBoxLayout>

namespace fr::ui {

RouteCutForm::RouteCutForm(QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("Crop route"));
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

    timeLabel_ = new QLabel(tr("&Time:"), this);
    timeTextbox_ = new QLineEdit(this);
    timeTextbox_->setFixedWidth(156);
    timeLabel_->setBuddy(timeTextbox_);
    cutBefore_ = new QRadioButton(tr("Delete route &before"), this);
    cutAfter_ = new QRadioButton(tr("Delete route &after"), this);
    auto* group = new QButtonGroup(this);
    group->addButton(cutBefore_);
    group->addButton(cutAfter_);
    ok_ = new QPushButton(tr("OK"), this);
    cancel_ = new QPushButton(tr("Cancel"), this);
    ok_->setDefault(true);

    auto* buttons = new QHBoxLayout();
    buttons->addWidget(ok_);
    buttons->addWidget(cancel_);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(12, 9, 12, 12);
    root->setSpacing(3);
    root->addWidget(timeLabel_);
    root->addWidget(timeTextbox_);
    root->addSpacing(6);
    root->addWidget(cutBefore_);
    root->addWidget(cutAfter_);
    root->addSpacing(9);
    root->addLayout(buttons);

    setTabOrder(timeTextbox_, cutBefore_);
    setTabOrder(cutBefore_, cutAfter_);
    setTabOrder(cutAfter_, ok_);
    setTabOrder(ok_, cancel_);

    connect(ok_, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancel_, &QPushButton::clicked, this, &QDialog::reject);
    timeTextbox_->installEventFilter(this);
    setFixedSize(sizeHint().expandedTo(QSize(183, 140)));
}

void RouteCutForm::setInitialTime(const DateTime& v) {
    initialTime_ = v;
    timeTextbox_->setText(LapTimeForm::formatTime(initialTime_.toLocalTime(), false));
}

DateTime RouteCutForm::time() const { return LapTimeForm::parseTime(timeTextbox_->text(), initialTime_); }

CutType RouteCutForm::cutType() const { return cutBefore_->isChecked() ? CutType::Before : CutType::After; }

void RouteCutForm::setCutType(CutType v) {
    cutBefore_->setChecked(v == CutType::Before);
    cutAfter_->setChecked(v == CutType::After);
}

bool RouteCutForm::eventFilter(QObject* watched, QEvent* event) {
    if (watched == timeTextbox_) {
        if (event->type() == QEvent::FocusIn) {
            QTimer::singleShot(0, timeTextbox_, [this] { timeTextbox_->selectAll(); });
        } else if (event->type() == QEvent::FocusOut) {
            const DateTime t = time();
            timeTextbox_->setText(LapTimeForm::formatTime(t.toLocalTime(), t.date() != initialTime_.date()));
        }
    }
    return QDialog::eventFilter(watched, event);
}

}  // namespace fr::ui
