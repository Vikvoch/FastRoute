#include "ui/dialogs/ExportImageSizeSelector.h"

#include "core/Foundation.h"
#include "core/Strings.h"

#include <QComboBox>
#include <QEvent>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace fr::ui {

namespace {
constexpr double minImagePercentualSize = 0.5;
constexpr double maxImagePercentualSize = 2.0;
}  // namespace

QString ExportImageSizeSelector::formatPercent(double value) {
    // .NET "p0" (en-US pattern "n %"), rounding half away from zero.
    return QString::number(static_cast<qint64>(std::round(value * 100.0))) + QStringLiteral(" %");
}

std::optional<double> ExportImageSizeSelector::parsePercent(const QString& text) {
    const QString s = QString(text).remove(QLatin1Char('%')).trimmed().remove(QChar(0x00A0));
    if (s.isEmpty()) return std::nullopt;
    bool ok = false;
    double v = QLocale().toDouble(s, &ok);
    if (!ok) v = QLocale::c().toDouble(s, &ok);
    if (!ok) return std::nullopt;
    return v;
}

ExportImageSizeSelector::ExportImageSizeSelector(QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("Image properties"));
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

    sizeLabel_ = new QLabel(tr("Image &size"), this);
    percentualSizeComboBox_ = new QComboBox(this);
    percentualSizeComboBox_->setEditable(true);
    percentualSizeComboBox_->setInsertPolicy(QComboBox::NoInsert);
    percentualSizeComboBox_->addItems({tr("50 %"), tr("75 %"), tr("100 %"), tr("125 %"), tr("150 %"), tr("200 %")});
    percentualSizeComboBox_->setMinimumWidth(99);
    sizeLabel_->setBuddy(percentualSizeComboBox_);
    sizeInPixels_ = new QLabel(tr("1000 x 1000 pixels"), this);

    auto* panel = new QVBoxLayout();
    panel->setContentsMargins(0, 0, 0, 0);
    panel->setSpacing(3);
    panel->addWidget(percentualSizeComboBox_);
    panel->addWidget(sizeInPixels_);

    auto* table = new QGridLayout();
    table->setContentsMargins(0, 0, 0, 0);
    table->setHorizontalSpacing(3);
    table->addWidget(sizeLabel_, 0, 0, Qt::AlignLeft | Qt::AlignTop);
    table->addLayout(panel, 0, 1);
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

    setTabOrder(percentualSizeComboBox_, ok_);
    setTabOrder(ok_, cancel_);

    connect(ok_, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancel_, &QPushButton::clicked, this, &QDialog::reject);
    connect(percentualSizeComboBox_, &QComboBox::currentTextChanged, this, [this] { calculateSize(); });
    percentualSizeComboBox_->installEventFilter(this);
    if (percentualSizeComboBox_->lineEdit()) percentualSizeComboBox_->lineEdit()->installEventFilter(this);

    percentualSizeComboBox_->setCurrentText(QString());
    percentualSizeComboBox_->setCurrentText(formatPercent(percentualImageSize()));
    setFixedSize(sizeHint().expandedTo(QSize(211, 93)));
}

void ExportImageSizeSelector::setSizeCalculator(const SizeCalculatorDelegate& v) {
    sizeCalculator_ = v;
    calculateSize();
}

double ExportImageSizeSelector::percentualImageSize() const {
    const double result = parsePercent(percentualSizeComboBox_->currentText()).value_or(100.0);
    return std::min(maxImagePercentualSize, std::max(minImagePercentualSize, result / 100.0));
}

void ExportImageSizeSelector::setPercentualImageSize(double v) { percentualSizeComboBox_->setCurrentText(formatPercent(v)); }

QSize ExportImageSizeSelector::imageSize() const {
    if (sizeCalculator_) return sizeCalculator_(percentualImageSize());
    return QSize();
}

void ExportImageSizeSelector::calculateSize() {
    if (sizeCalculator_) {
        const QSize size = sizeCalculator_(percentualImageSize());
        sizeInPixels_->setText(fr::format(Strings::SizeInPixels(), size.width(), size.height()));
    } else {
        sizeInPixels_->setText(QString());
    }
}

bool ExportImageSizeSelector::eventFilter(QObject* watched, QEvent* event) {
    // C# Leave event: reformat the entered text.
    if (event->type() == QEvent::FocusOut && (watched == percentualSizeComboBox_ || watched == percentualSizeComboBox_->lineEdit())) {
        percentualSizeComboBox_->setCurrentText(formatPercent(percentualImageSize()));
    }
    return QDialog::eventFilter(watched, event);
}

}  // namespace fr::ui
