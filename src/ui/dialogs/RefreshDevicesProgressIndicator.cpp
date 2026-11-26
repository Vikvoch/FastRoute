#include "ui/dialogs/RefreshDevicesProgressIndicator.h"

#include "core/importers/SupportedImportFormatManager.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPointer>
#include <QProgressBar>
#include <QPushButton>
#include <QVBoxLayout>

namespace fr::ui {

using importers::SupportedImportFormatManager;

RefreshDevicesProgressIndicator::RefreshDevicesProgressIndicator(QWidget* parent) : QDialog(parent) {
    initializeComponent();
    // The events are raised on the refresh thread: marshal to the GUI thread (C# BeginInvoke).
    QPointer<RefreshDevicesProgressIndicator> self(this);
    progressToken_ = SupportedImportFormatManager::refreshProgressChanged().connect([self](const QString& message, int percent) {
        if (!self) return;
        QMetaObject::invokeMethod(
            self.data(), [self, message, percent] { if (self) self->refreshProgressChanged(message, percent); }, Qt::QueuedConnection);
    });
    completedToken_ = SupportedImportFormatManager::refreshCompleted().connect([self] {
        if (!self) return;
        QMetaObject::invokeMethod(self.data(), [self] { if (self) self->refreshCompleted(); }, Qt::QueuedConnection);
    });
    status_->setText(QString());
}

RefreshDevicesProgressIndicator::~RefreshDevicesProgressIndicator() {
    SupportedImportFormatManager::refreshProgressChanged().disconnect(progressToken_);
    SupportedImportFormatManager::refreshCompleted().disconnect(completedToken_);
}

void RefreshDevicesProgressIndicator::initializeComponent() {
    setWindowTitle(tr("Supported GPS devices"));
    setWindowFlags(Qt::Dialog | Qt::CustomizeWindowHint | Qt::WindowTitleHint);  // ControlBox = false

    status_ = new QLabel(tr("Reading data..."), this);
    progressBar_ = new QProgressBar(this);
    progressBar_->setRange(0, 100);
    progressBar_->setValue(0);
    progressBar_->setTextVisible(false);
    progressBar_->setMinimumSize(433, 28);
    cancel_ = new QPushButton(tr("Cancel"), this);
    cancel_->setMinimumSize(123, 28);

    auto* buttons = new QHBoxLayout;
    buttons->addStretch();
    buttons->addWidget(cancel_);
    buttons->addStretch();

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 11, 14, 14);
    layout->setSpacing(4);
    layout->addWidget(status_);
    layout->addWidget(progressBar_);
    layout->addSpacing(4);
    layout->addLayout(buttons);
    layout->setSizeConstraint(QLayout::SetFixedSize);  // FixedDialog

    // C#: DialogResult = Cancel (the refresh thread keeps running).
    connect(cancel_, &QPushButton::clicked, this, &QDialog::reject);
}

void RefreshDevicesProgressIndicator::refreshProgressChanged(const QString& message, int percent) {
    status_->setText(message);
    progressBar_->setValue(percent);
}

void RefreshDevicesProgressIndicator::refreshCompleted() { accept(); }

QString RefreshDevicesProgressIndicator::statusText() const { return status_->text(); }

int RefreshDevicesProgressIndicator::progressValue() const { return progressBar_->value(); }

}  // namespace fr::ui
