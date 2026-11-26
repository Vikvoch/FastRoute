#include "ui/dialogs/ExportImageSizeAndQualitySelector.h"

#include "core/Foundation.h"
#include "core/Strings.h"

#include <QComboBox>
#include <QEvent>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>

namespace fr::ui {

namespace {
constexpr double minImageQuality = 0.1;
constexpr double maxImageQuality = 1.0;
constexpr double minImagePercentualSize = 0.5;
constexpr double maxImagePercentualSize = 2.0;
}  // namespace

ExportImageSizeAndQualitySelector::ExportImageSizeAndQualitySelector(QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("Image properties"));
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

    sizeLabel_ = new QLabel(tr("Image &size"), this);
    percentualSizeComboBox_ = new QComboBox(this);
    percentualSizeComboBox_->setEditable(true);
    percentualSizeComboBox_->setInsertPolicy(QComboBox::NoInsert);
    percentualSizeComboBox_->addItems({tr("50 %"), tr("75 %"), tr("100 %"), tr("125 %"), tr("150 %"), tr("200 %")});
    percentualSizeComboBox_->setMinimumWidth(112);
    sizeLabel_->setBuddy(percentualSizeComboBox_);
    sizeInPixels_ = new QLabel(tr("1000 x 1000 pixels"), this);

    imageQualityLabel_ = new QLabel(tr("Image &quality"), this);
    imageQualityComboBox_ = new QComboBox(this);
    imageQualityComboBox_->setEditable(true);
    imageQualityComboBox_->setInsertPolicy(QComboBox::NoInsert);
    imageQualityComboBox_->addItems({tr("10 %"), tr("20 %"), tr("30 %"), tr("40 %"), tr("50 %"), tr("60 %"), tr("70 %"),
                                     tr("80 %"), tr("90 %"), tr("100 %")});
    imageQualityComboBox_->setMinimumWidth(112);
    imageQualityLabel_->setBuddy(imageQualityComboBox_);

    auto* panel = new QVBoxLayout();
    panel->setContentsMargins(0, 0, 0, 0);
    panel->setSpacing(3);
    panel->addWidget(percentualSizeComboBox_);
    panel->addWidget(sizeInPixels_);

    auto* table = new QGridLayout();
    table->setContentsMargins(0, 0, 0, 0);
    table->setHorizontalSpacing(6);
    table->setVerticalSpacing(3);
    table->addWidget(sizeLabel_, 0, 0, Qt::AlignLeft | Qt::AlignTop);
    table->addLayout(panel, 0, 1);
    table->addWidget(imageQualityLabel_, 1, 0, Qt::AlignLeft | Qt::AlignVCenter);
    table->addWidget(imageQualityComboBox_, 1, 1);
    table->setColumnStretch(1, 1);

    ok_ = new QPushButton(tr("OK"), this);
    cancel_ = new QPushButton(tr("Cancel"), this);
    ok_->setDefault(true);
    auto* buttons = new QHBoxLayout();
    buttons->addStretch();
    buttons->addWidget(ok_);
    buttons->addWidget(cancel_);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->addLayout(table);
    root->addStretch();
    root->addLayout(buttons);

    setTabOrder(percentualSizeComboBox_, imageQualityComboBox_);
    setTabOrder(imageQualityComboBox_, ok_);
    setTabOrder(ok_, cancel_);

    connect(ok_, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancel_, &QPushButton::clicked, this, &QDialog::reject);
    connect(percentualSizeComboBox_, &QComboBox::currentTextChanged, this, [this] { calculateSize(); });
    for (QComboBox* c : {percentualSizeComboBox_, imageQualityComboBox_}) {
        c->installEventFilter(this);
        if (c->lineEdit()) c->lineEdit()->installEventFilter(this);
    }

    percentualSizeComboBox_->setCurrentText(QString());
    imageQualityComboBox_->setCurrentText(QString());
    percentualSizeComboBox_->setCurrentText(ExportImageSizeSelector::formatPercent(percentualImageSize()));
    imageQualityComboBox_->setCurrentText(ExportImageSizeSelector::formatPercent(imageQuality()));
    setFixedSize(sizeHint().expandedTo(QSize(211, 119)));
}

void ExportImageSizeAndQualitySelector::setSizeCalculator(const SizeCalculatorDelegate& v) {
    sizeCalculator_ = v;
    calculateSize();
}

double ExportImageSizeAndQualitySelector::percentualImageSize() const {
    const double result = ExportImageSizeSelector::parsePercent(percentualSizeComboBox_->currentText()).value_or(100.0);
    return std::min(maxImagePercentualSize, std::max(minImagePercentualSize, result / 100.0));
}

void ExportImageSizeAndQualitySelector::setPercentualImageSize(double v) {
    percentualSizeComboBox_->setCurrentText(ExportImageSizeSelector::formatPercent(v));
}

QSize ExportImageSizeAndQualitySelector::imageSize() const {
    if (sizeCalculator_) return sizeCalculator_(percentualImageSize());
    return QSize();
}

double ExportImageSizeAndQualitySelector::imageQuality() const {
    const double result = ExportImageSizeSelector::parsePercent(imageQualityComboBox_->currentText()).value_or(80.0);
    return std::min(maxImageQuality, std::max(minImageQuality, result / 100.0));
}

void ExportImageSizeAndQualitySelector::setImageQuality(double v) {
    imageQualityComboBox_->setCurrentText(ExportImageSizeSelector::formatPercent(v));
}

void ExportImageSizeAndQualitySelector::calculateSize() {
    if (sizeCalculator_) {
        const QSize size = sizeCalculator_(percentualImageSize());
        sizeInPixels_->setText(fr::format(Strings::SizeInPixels(), size.width(), size.height()));
    } else {
        sizeInPixels_->setText(QString());
    }
}

bool ExportImageSizeAndQualitySelector::eventFilter(QObject* watched, QEvent* event) {
    if (event->type() == QEvent::FocusOut) {
        if (watched == percentualSizeComboBox_ || watched == percentualSizeComboBox_->lineEdit())
            percentualSizeComboBox_->setCurrentText(ExportImageSizeSelector::formatPercent(percentualImageSize()));
        else if (watched == imageQualityComboBox_ || watched == imageQualityComboBox_->lineEdit())
            imageQualityComboBox_->setCurrentText(ExportImageSizeSelector::formatPercent(imageQuality()));
    }
    return QDialog::eventFilter(watched, event);
}

}  // namespace fr::ui
