#include "core/importers/PersonSessionSelector.h"

#include "core/importers/PolarSession.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace fr::importers {

PersonSessionSelector::PersonSessionSelector(const std::vector<PolarPersonPtr>& persons, QWidget* parent) : QDialog(parent) {
    initializeComponent();
    setPersons(persons);
}

void PersonSessionSelector::initializeComponent() {
    // Layout from PersonSessionSelector.resx: client size 185x129; "&Name:" label + combo, "&Session:" label + combo,
    // OK / Cancel buttons (75x23).
    setWindowTitle(tr("Select session"));
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint & ~Qt::WindowMaximizeButtonHint & ~Qt::WindowMinimizeButtonHint);
    personLabel_ = new QLabel(tr("&Name:"), this);
    personsComboBox_ = new QComboBox(this);
    personsComboBox_->setMinimumWidth(155);
    personLabel_->setBuddy(personsComboBox_);
    sessionLabel_ = new QLabel(tr("&Session:"), this);
    sessionsComboBox_ = new QComboBox(this);
    sessionsComboBox_->setMinimumWidth(155);
    sessionLabel_->setBuddy(sessionsComboBox_);
    ok_ = new QPushButton(tr("OK"), this);
    cancel_ = new QPushButton(tr("Cancel"), this);
    ok_->setDefault(true);
    ok_->setFixedSize(75, 23);
    cancel_->setFixedSize(75, 23);

    auto* buttons = new QHBoxLayout();
    buttons->addWidget(ok_);
    buttons->addWidget(cancel_);
    buttons->addStretch();
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(personLabel_);
    layout->addWidget(personsComboBox_);
    layout->addWidget(sessionLabel_);
    layout->addWidget(sessionsComboBox_);
    layout->addSpacing(8);
    layout->addLayout(buttons);
    layout->setSizeConstraint(QLayout::SetFixedSize);

    connect(personsComboBox_, &QComboBox::currentIndexChanged, this, [this] { personsComboBoxSelectedIndexChanged(); });
    connect(ok_, &QPushButton::clicked, this, [this] { okClick(); });
    connect(cancel_, &QPushButton::clicked, this, [this] { done(QDialog::Rejected); });
}

void PersonSessionSelector::setPersons(const std::vector<PolarPersonPtr>& v) {
    persons_ = v;
    personsComboBox_->clear();
    for (const auto& person : persons_) personsComboBox_->addItem(person->toString());
    personsComboBoxSelectedIndexChanged();
}

void PersonSessionSelector::personsComboBoxSelectedIndexChanged() {
    const int index = personsComboBox_->currentIndex();
    if (index < 0 || index >= static_cast<int>(persons_.size())) return;
    sessionsComboBox_->clear();
    for (const auto& session : persons_[static_cast<size_t>(index)]->sessions()) sessionsComboBox_->addItem(session->toString());
}

PolarSessionPtr PersonSessionSelector::selectedSession() const {
    const int personIndex = personsComboBox_->currentIndex();
    const int sessionIndex = sessionsComboBox_->currentIndex();
    if (personIndex < 0 || personIndex >= static_cast<int>(persons_.size())) return nullptr;
    const auto& sessions = persons_[static_cast<size_t>(personIndex)]->sessions();
    if (sessionIndex < 0 || sessionIndex >= static_cast<int>(sessions.size())) return nullptr;
    return sessions[static_cast<size_t>(sessionIndex)];
}

void PersonSessionSelector::okClick() { done(selectedSession() ? QDialog::Accepted : QDialog::Rejected); }

}  // namespace fr::importers
