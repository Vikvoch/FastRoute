#include "ui/dialogs/ColorRangeIntervalEditor.h"

#include "core/numeric/NumericConverter.h"

#include <QEvent>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

namespace fr::ui {

ColorRangeIntervalEditor::ColorRangeIntervalEditor(const numeric::NumericConverterPtr& numericConverter, double intervalStart,
                                                   double intervalEnd, QWidget* parent)
    : QDialog(parent), numericConverter_(numericConverter), intervalStart_(intervalStart), intervalEnd_(intervalEnd) {
    setWindowTitle(tr("Interval"));
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

    auto* infoLabel = new QLabel(tr("Set the start and end values of the color range slider control."), this);
    infoLabel->setWordWrap(true);
    infoLabel->setFrameShape(QFrame::Box);
    infoLabel->setContentsMargins(4, 4, 4, 4);
    infoLabel->setAutoFillBackground(true);
    QPalette pal = infoLabel->palette();
    pal.setColor(QPalette::Window, pal.color(QPalette::ToolTipBase));  // SystemColors.Info
    pal.setColor(QPalette::WindowText, pal.color(QPalette::ToolTipText));
    infoLabel->setPalette(pal);
    infoLabel->setMinimumHeight(51);

    intervalStartTextbox_ = new QLineEdit(this);
    intervalEndTextbox_ = new QLineEdit(this);
    intervalStartTextbox_->setFixedWidth(137);
    intervalEndTextbox_->setFixedWidth(137);
    auto* intervalStartLabel = new QLabel(tr("Interval &start"), this);
    auto* intervalEndLabel = new QLabel(tr("Interval &end"), this);
    intervalStartLabel->setBuddy(intervalStartTextbox_);
    intervalEndLabel->setBuddy(intervalEndTextbox_);

    auto* ok = new QPushButton(tr("OK"), this);
    auto* cancel = new QPushButton(tr("Cancel"), this);
    ok->setDefault(true);
    connect(ok, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);

    auto* grid = new QGridLayout();
    grid->addWidget(intervalStartLabel, 0, 0);
    grid->addWidget(intervalStartTextbox_, 0, 1);
    grid->addWidget(intervalEndLabel, 1, 0);
    grid->addWidget(intervalEndTextbox_, 1, 1);
    auto* buttons = new QHBoxLayout();
    buttons->addStretch();
    buttons->addWidget(ok);
    buttons->addWidget(cancel);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 9, 12, 12);
    layout->addWidget(infoLabel);
    layout->addLayout(grid);
    layout->addLayout(buttons);
    layout->setSizeConstraint(QLayout::SetFixedSize);
    setTabOrder(intervalStartTextbox_, intervalEndTextbox_);
    setTabOrder(intervalEndTextbox_, ok);
    setTabOrder(ok, cancel);

    connect(intervalStartTextbox_, &QLineEdit::textChanged, this, [this](const QString& text) {
        if (!numericConverter_) return;
        if (const auto v = numericConverter_->toNumeric(text)) intervalStart_ = *v;
    });
    connect(intervalEndTextbox_, &QLineEdit::textChanged, this, [this](const QString& text) {
        if (!numericConverter_) return;
        if (const auto v = numericConverter_->toNumeric(text)) intervalEnd_ = *v;
    });
    intervalStartTextbox_->installEventFilter(this);
    intervalEndTextbox_->installEventFilter(this);
    updateUI();
}

void ColorRangeIntervalEditor::setNumericConverter(const numeric::NumericConverterPtr& value) {
    numericConverter_ = value;
    updateUI();
}

void ColorRangeIntervalEditor::setIntervalStart(double value) {
    intervalStart_ = std::min(value, intervalEnd_);
    updateUI();
}

void ColorRangeIntervalEditor::setIntervalEnd(double value) {
    intervalEnd_ = std::max(value, intervalStart_);
    updateUI();
}

void ColorRangeIntervalEditor::updateUI() {
    if (!numericConverter_) return;
    const double start = intervalStart_, end = intervalEnd_;  // setText re-parses through textChanged
    intervalStartTextbox_->setText(numericConverter_->toString(start));
    intervalEndTextbox_->setText(numericConverter_->toString(end));
    intervalStart_ = start;
    intervalEnd_ = end;
}

bool ColorRangeIntervalEditor::eventFilter(QObject* watched, QEvent* event) {
    auto* edit = qobject_cast<QLineEdit*>(watched);
    if (edit && (edit == intervalStartTextbox_ || edit == intervalEndTextbox_)) {
        if (event->type() == QEvent::FocusIn) QTimer::singleShot(0, edit, &QLineEdit::selectAll);
        else if (event->type() == QEvent::FocusOut) updateUI();
    }
    return QDialog::eventFilter(watched, event);
}

}  // namespace fr::ui
