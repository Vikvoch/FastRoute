#include "ui/dialogs/UploadEventForm.h"

#include "core/ApplicationSettings.h"
#include "core/EventDatabase.h"
#include "core/exporters/DatabaseExporter.h"
#include "ui/DatabaseClient.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFutureWatcher>
#include <QLabel>
#include <QLocale>
#include <QProgressBar>
#include <QPushButton>
#include <QVBoxLayout>
#include <QtConcurrent/QtConcurrentRun>

namespace fr::ui {

namespace {
// What the worker thread returns; exceptions do not cross threads by themselves.
struct Prepared {
    exporters::DatabaseExporter::Upload upload;
    QString error;
};
}  // namespace

UploadEventForm::UploadEventForm(const ApplicationSettingsPtr& applicationSettings, const std::vector<exporters::DatabaseExporter::MapSource>& maps,
                                 const QString& folder, QWidget* parent)
    : QDialog(parent), applicationSettings_(applicationSettings), maps_(maps), folder_(folder) {
    setWindowTitle(tr("Upload to the website"));
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);
    client_ = new DatabaseClient(applicationSettings_->databaseUrl(), applicationSettings_->databaseToken(), this);

    const database::EventInfo event = database::readEvent(folder);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(8);
    QStringList title{QLocale().toString(event.date, QLocale::ShortFormat)};
    for (const QString& s : {event.name, event.location})
        if (!s.isEmpty()) title << s;
    auto* name = new QLabel(title.join(QStringLiteral(" \u00b7 ")), this);
    name->setTextFormat(Qt::PlainText);
    name->setWordWrap(true);
    layout->addWidget(name);
    if (maps_.size() > 1) {
        QString text = tr("Maps: %1").arg(maps_.size());
        if (exporters::DatabaseExporter::hasGap(exporters::DatabaseExporter::arrange(maps_))) text += QLatin1Char('\n') + tr("A part of the run between the maps is missing, so the distance and time may be incomplete.");
        auto* mapCount = new QLabel(text, this);
        mapCount->setObjectName("maps");
        mapCount->setWordWrap(true);
        layout->addWidget(mapCount);
    }
    overwrite_ = new QCheckBox(tr("Also replace details edited on the website"), this);
    overwrite_->setObjectName("overwrite");
    layout->addWidget(overwrite_);
    progress_ = new QProgressBar(this);
    progress_->setObjectName("progress");
    progress_->setTextVisible(false);
    progress_->setRange(0, 1000);
    layout->addWidget(progress_);
    status_ = new QLabel(this);
    status_->setObjectName("status");
    status_->setWordWrap(true);
    status_->setMinimumWidth(380);
    status_->setOpenExternalLinks(true);
    status_->setTextInteractionFlags(Qt::TextBrowserInteraction);
    layout->addWidget(status_);
    layout->addStretch(1);
    auto* buttons = new QDialogButtonBox(this);
    upload_ = buttons->addButton(tr("Upload"), QDialogButtonBox::ActionRole);
    upload_->setObjectName("upload");
    upload_->setDefault(true);
    close_ = buttons->addButton(tr("Cancel"), QDialogButtonBox::RejectRole);
    layout->addWidget(buttons);

    connect(upload_, &QPushButton::clicked, this, &UploadEventForm::start);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);  // closing stops the upload
    connect(client_, &DatabaseClient::progress, this, [this](qint64 sent, qint64 total) {
        progress_->setRange(0, 1000);
        progress_->setValue(total > 0 ? static_cast<int>(1000 * sent / total) : 0);
        const auto megabytes = [](qint64 bytes) { return QLocale().toString(static_cast<double>(bytes) / 1e6, 'f', 1); };
        status_->setText(tr("Uploading %1 of %2 MB...").arg(megabytes(sent), megabytes(total)));
    });
    connect(client_, &DatabaseClient::failed, this, [this](const QString& message) { showStatus(message.toHtmlEscaped().replace(QLatin1Char('\n'), QStringLiteral("<br>")), false); });
    connect(client_, &DatabaseClient::uploaded, this, [this] {
        const QString url = DatabaseClient::eventUrl(applicationSettings_->databaseUrl(), eventId_).toString(QUrl::FullyEncoded);
        showStatus(tr("Uploaded.") + QStringLiteral(" <a href=\"%1\">%2</a>").arg(url.toHtmlEscaped(), tr("Open on the website").toHtmlEscaped()), true);
    });
}

void UploadEventForm::showStatus(const QString& text, bool finished) {
    status_->setTextFormat(Qt::RichText);
    status_->setText(text);
    progress_->setRange(0, 1000);
    progress_->setValue(finished ? 1000 : 0);
    upload_->setEnabled(!finished);
    overwrite_->setEnabled(!finished);
    close_->setText(tr("Close"));
    if (finished) close_->setDefault(true);
}

void UploadEventForm::start() {
    upload_->setEnabled(false);
    overwrite_->setEnabled(false);
    close_->setText(tr("Cancel"));
    status_->setText(tr("Preparing the images..."));
    progress_->setRange(0, 0);
    try {
        eventId_ = database::ensureUuid(folder_);
        const exporters::DatabaseExporter exporter(maps_, database::readEvent(folder_));
        auto* watcher = new QFutureWatcher<Prepared>(this);
        connect(watcher, &QFutureWatcher<Prepared>::finished, this, [this, watcher] {
            const Prepared prepared = watcher->result();
            watcher->deleteLater();
            if (!isVisible()) return;
            if (prepared.error.isEmpty()) client_->upload(prepared.upload, overwrite_->isChecked());
            else showStatus(prepared.error.toHtmlEscaped(), false);
        });
        watcher->setFuture(QtConcurrent::run([exporter]() -> Prepared {
            try {
                return {exporter.create(), QString()};
            } catch (const std::exception& e) {
                return {{}, QString::fromUtf8(e.what())};
            }
        }));
    } catch (const std::exception& e) {
        showStatus(QString::fromUtf8(e.what()).toHtmlEscaped(), false);
    }
}

}  // namespace fr::ui
