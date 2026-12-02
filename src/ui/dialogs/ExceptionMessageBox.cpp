#include "ui/dialogs/ExceptionMessageBox.h"

#include "core/Foundation.h"

#include <QApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStyle>
#include <QVBoxLayout>

namespace fr::ui {

namespace {
QString messageOf(const std::exception& exception) {
    if (const auto* frException = dynamic_cast<const fr::Exception*>(&exception)) return frException->message();
    return QString::fromLocal8Bit(exception.what());
}
}  // namespace

ExceptionMessageBox::ExceptionMessageBox(const QString& title, const std::exception& exception, QWidget* parent)
    : QDialog(parent) {
    init(title, messageOf(exception), QString());
}

ExceptionMessageBox::ExceptionMessageBox(const QString& title, const QString& message, const QString& details, QWidget* parent)
    : QDialog(parent) {
    init(title, message, details);
}

void ExceptionMessageBox::init(const QString& title, const QString& message, const QString& details) {
    setWindowTitle(title);
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

    auto* errorIcon = new QLabel(this);
    errorIcon->setPixmap(style()->standardIcon(QStyle::SP_MessageBoxCritical).pixmap(32, 32));
    errorIcon->setFixedSize(32, 32);
    errorMessage_ = new QLabel(message, this);
    errorMessage_->setWordWrap(true);
    errorMessage_->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    errorMessage_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    errorMessage_->setMinimumHeight(54);

    stackTrace_ = new QPlainTextEdit(this);
    stackTrace_->setReadOnly(true);
    stackTrace_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    QString text = message + QLatin1Char('\n') + QString(100, QLatin1Char('-')) + QLatin1Char('\n');
    if (!details.isEmpty()) text += details + QStringLiteral("\n\n");
    stackTrace_->setPlainText(text);
    stackTrace_->setVisible(false);

    showStackTrace_ = new QPushButton(tr("Show &detailed error information"), this);
    hideStackTrace_ = new QPushButton(tr("Hide &detailed error information"), this);
    hideStackTrace_->setVisible(false);
    // Keep OK the default button (Enter closes the dialog) even when a details button has focus.
    showStackTrace_->setAutoDefault(false);
    hideStackTrace_->setAutoDefault(false);
    ok_ = new QPushButton(tr("OK"), this);
    ok_->setDefault(true);
    connect(showStackTrace_, &QPushButton::clicked, this, &ExceptionMessageBox::showStackTraceClicked);
    connect(hideStackTrace_, &QPushButton::clicked, this, &ExceptionMessageBox::hideStackTraceClicked);
    connect(ok_, &QPushButton::clicked, this, &QDialog::accept);

    auto* top = new QHBoxLayout();
    top->addWidget(errorIcon, 0, Qt::AlignTop);
    top->addSpacing(14);
    top->addWidget(errorMessage_, 1);
    auto* buttons = new QHBoxLayout();
    buttons->addStretch();
    buttons->addWidget(showStackTrace_);
    buttons->addWidget(hideStackTrace_);
    buttons->addWidget(ok_);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 9, 12, 12);
    layout->addLayout(top);
    layout->addWidget(stackTrace_, 1);
    layout->addLayout(buttons);

    setMinimumSize(482, HeightWhenStackTraceHidden);
    setMaximumSize(2048, HeightWhenStackTraceHidden);
    resize(482, HeightWhenStackTraceHidden);
    setTabOrder(showStackTrace_, hideStackTrace_);
    setTabOrder(hideStackTrace_, ok_);
}

QString ExceptionMessageBox::message() const { return errorMessage_->text(); }
QString ExceptionMessageBox::details() const { return stackTrace_->toPlainText(); }
bool ExceptionMessageBox::stackTraceVisible() const { return !stackTrace_->isHidden(); }

void ExceptionMessageBox::setStackTraceVisible(bool visible) {
    if (visible) showStackTraceClicked();
    else hideStackTraceClicked();
}

void ExceptionMessageBox::showStackTraceClicked() {
    stackTrace_->setVisible(true);
    showStackTrace_->setVisible(false);
    hideStackTrace_->setVisible(true);
    setMaximumSize(2048, 2048);
    resize(width(), heightWhenStackTraceVisible_);
}

void ExceptionMessageBox::hideStackTraceClicked() {
    stackTrace_->setVisible(false);
    hideStackTrace_->setVisible(false);
    showStackTrace_->setVisible(true);
    setMaximumSize(2048, HeightWhenStackTraceHidden);
    resize(width(), HeightWhenStackTraceHidden);
}

void ExceptionMessageBox::resizeEvent(QResizeEvent* e) {
    QDialog::resizeEvent(e);
    if (!stackTrace_->isHidden()) heightWhenStackTraceVisible_ = height();
}

}  // namespace fr::ui
