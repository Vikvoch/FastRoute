#include "core/importers/SessionSelector.h"

#include <QComboBox>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>

namespace fr::importers {

SessionSelector::SessionSelector(QWidget* parent) : QDialog(parent) { initializeComponent(); }

void SessionSelector::initializeComponent() {
    // Layout from SessionSelector.resx: client size 185x98, label at (12,9), combo (15,25) 155x21,
    // OK (15,59) and Cancel (96,59) 75x23.
    setWindowTitle(tr("Select session"));
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint & ~Qt::WindowMaximizeButtonHint & ~Qt::WindowMinimizeButtonHint);

    activityLabel_ = new QLabel(tr("&Session:"), this);
    sessionsComboBox_ = new QComboBox(this);
    sessionsComboBox_->setEditable(false);  // DropDownList
    sessionsComboBox_->setMinimumWidth(155);
    activityLabel_->setBuddy(sessionsComboBox_);

    ok_ = new QPushButton(tr("OK"), this);
    cancel_ = new QPushButton(tr("Cancel"), this);
    ok_->setDefault(true);  // AcceptButton
    ok_->setFixedSize(75, 23);
    cancel_->setFixedSize(75, 23);

    auto* buttons = new QHBoxLayout();
    buttons->addWidget(ok_);
    buttons->addWidget(cancel_);
    buttons->addStretch();

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(activityLabel_);
    layout->addWidget(sessionsComboBox_);
    layout->addSpacing(8);
    layout->addLayout(buttons);
    layout->setSizeConstraint(QLayout::SetFixedSize);

    connect(ok_, &QPushButton::clicked, this, [this] { done(QDialog::Accepted); });
    connect(cancel_, &QPushButton::clicked, this, [this] { done(QDialog::Rejected); });  // CancelButton (Esc also rejects)
}

void SessionSelector::setSessions(const QStringList& v) {
    sessions_ = v;
    sessionsComboBox_->clear();
    sessionsComboBox_->addItems(sessions_);
    int width = 0;
    const QFontMetrics fm(sessionsComboBox_->font());
    for (const QString& session : sessions_) width = std::max(width, fm.horizontalAdvance(session));
    width += 32;
    if (width > sessionsComboBox_->minimumWidth()) sessionsComboBox_->setMinimumWidth(width);
}

QString SessionSelector::selectedSession() const {
    const int index = sessionsComboBox_->currentIndex();
    return index >= 0 && index < sessions_.size() ? sessions_[index] : QString();
}

void SessionSelector::setSelectedSession(const QString& v) { sessionsComboBox_->setCurrentIndex(sessions_.indexOf(v)); }

int SessionSelector::selectedIndex() const { return sessionsComboBox_->currentIndex(); }

void SessionSelector::setSelectedIndex(int index) { sessionsComboBox_->setCurrentIndex(index); }

}  // namespace fr::importers
