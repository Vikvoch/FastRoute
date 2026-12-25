#include "ui/dialogs/DatabaseSettingsForm.h"

#include "core/ApplicationSettings.h"
#include "ui/DatabaseClient.h"

#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

namespace fr::ui {

DatabaseSettingsForm::DatabaseSettingsForm(const ApplicationSettingsPtr& applicationSettings, QWidget* parent)
    : QDialog(parent), applicationSettings_(applicationSettings) {
    setWindowTitle(tr("Event database"));
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);

    auto* grid = new QGridLayout(this);
    grid->setContentsMargins(12, 12, 12, 12);
    grid->setHorizontalSpacing(8);
    grid->setVerticalSpacing(6);
    grid->setColumnMinimumWidth(1, 340);
    grid->setColumnStretch(1, 1);
    const auto addField = [this, grid](const QString& caption, const char* objectName, const QString& text) {
        const int row = grid->rowCount();
        auto* e = new QLineEdit(text, this);
        e->setObjectName(QLatin1String(objectName));
        auto* label = new QLabel(caption, this);
        label->setBuddy(e);
        grid->addWidget(label, row, 0);
        grid->addWidget(e, row, 1);
        return e;
    };
    folder_ = addField(tr("Database folder"), "databaseFolder", QDir::toNativeSeparators(applicationSettings_->databaseFolder()));
    folder_->setReadOnly(true);
    auto* browse = new QPushButton(tr("Browse..."), this);
    grid->addWidget(browse, grid->rowCount() - 1, 2);
    registration_ = addField(tr("Registration number"), "registration", applicationSettings_->orisRegistration());
    registration_->setPlaceholderText(QStringLiteral("ABC0123"));
    registration_->setToolTip(tr("Finds your result in ORIS. It is not sent anywhere."));
    address_ = addField(tr("Website"), "address", applicationSettings_->databaseUrl());
    address_->setPlaceholderText(QStringLiteral("https://"));
    token_ = addField(tr("Upload token"), "token", applicationSettings_->databaseToken());
    token_->setEchoMode(QLineEdit::Password);
    token_->setToolTip(tr("Create it in the settings of the website."));
    test_ = new QPushButton(tr("Test"), this);
    test_->setObjectName("test");
    grid->addWidget(test_, grid->rowCount() - 1, 2);
    status_ = new QLabel(this);
    status_->setObjectName("status");
    status_->setTextFormat(Qt::PlainText);
    status_->setWordWrap(true);
    grid->addWidget(status_, grid->rowCount(), 1, 1, 2);
    grid->setRowStretch(grid->rowCount(), 1);

    auto* buttons = new QDialogButtonBox(this);
    auto* ok = buttons->addButton(tr("Save"), QDialogButtonBox::AcceptRole);
    ok->setObjectName("save");
    ok->setDefault(true);
    buttons->addButton(tr("Cancel"), QDialogButtonBox::RejectRole);
    grid->addWidget(buttons, grid->rowCount(), 0, 1, 3);
    for (QPushButton* b : {browse, test_}) b->setAutoDefault(false);

    connect(browse, &QPushButton::clicked, this, [this] {
        const QString folder = QFileDialog::getExistingDirectory(this, tr("Database folder"), folder_->text());
        if (!folder.isEmpty()) folder_->setText(QDir::toNativeSeparators(folder));
    });
    connect(test_, &QPushButton::clicked, this, &DatabaseSettingsForm::test);
    connect(buttons, &QDialogButtonBox::accepted, this, &DatabaseSettingsForm::save);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

void DatabaseSettingsForm::test() {
    delete client_;
    client_ = new DatabaseClient(address_->text(), token_->text(), this);
    test_->setEnabled(false);
    status_->setText(tr("Connecting..."));
    const auto show = [this](const QString& text) {
        status_->setText(text);
        test_->setEnabled(true);
    };
    connect(client_, &DatabaseClient::connected, this, [show] { show(tr("The address and the token work.")); });
    connect(client_, &DatabaseClient::failed, this, show);
    client_->check();
}

void DatabaseSettingsForm::save() {
    const QString address = address_->text().trimmed();
    if (!address.isEmpty() && !DatabaseClient::siteUrl(address).isValid()) {
        status_->setText(tr("The website address must start with https://"));
        return;
    }
    applicationSettings_->setDatabaseFolder(QDir::fromNativeSeparators(folder_->text()));
    applicationSettings_->setOrisRegistration(registration_->text().simplified().remove(QLatin1Char(' ')).toUpper());
    applicationSettings_->setDatabaseUrl(DatabaseClient::siteUrl(address).toString());
    applicationSettings_->setDatabaseToken(token_->text().trimmed());
    applicationSettings_->save();
    accept();
}

}  // namespace fr::ui
