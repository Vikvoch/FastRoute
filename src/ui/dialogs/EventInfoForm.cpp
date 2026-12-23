#include "ui/dialogs/EventInfoForm.h"

#include "core/OrisEvents.h"

#include <QDialogButtonBox>
#include <QDir>
#include <QFrame>
#include <QGridLayout>
#include <QLabel>
#include <QLocale>
#include <QPushButton>

namespace fr::ui {

EventInfoForm::EventInfoForm(const database::EventInfo& event, const QString& folder, QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("Event information"));
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);

    auto* grid = new QGridLayout(this);
    grid->setContentsMargins(16, 14, 16, 12);
    grid->setHorizontalSpacing(16);
    grid->setVerticalSpacing(6);
    grid->setColumnStretch(1, 1);
    grid->setColumnMinimumWidth(1, 320);

    const auto addValue = [this, grid](const QString& caption, const QString& text, const char* objectName) {
        const int row = grid->rowCount();
        auto* label = new QLabel(caption, this);
        label->setAlignment(Qt::AlignLeft | Qt::AlignTop);
        auto* value = new QLabel(text.isEmpty() ? QStringLiteral("\u2013") : text, this);
        value->setObjectName(QLatin1String(objectName));
        value->setTextFormat(Qt::PlainText);
        value->setTextInteractionFlags(Qt::TextSelectableByMouse);
        value->setWordWrap(true);
        grid->addWidget(label, row, 0);
        grid->addWidget(value, row, 1);
        return value;
    };
    const auto addLine = [this, grid] {
        auto* line = new QFrame(this);
        line->setFixedHeight(1);
        line->setStyleSheet(QStringLiteral("background: #E2E5EA;"));
        grid->addWidget(line, grid->rowCount(), 0, 1, 2);
    };

    QString date = event.date.isValid() ? QLocale().toString(event.date, QLocale::ShortFormat) : QString();
    if (event.startTime.isValid()) date += QStringLiteral("  ") + event.startTime.time().toString(QStringLiteral("H:mm"));

    addValue(tr("Map"), event.mapFile, "mapFile");
    addValue(tr("Route"), event.routeFile, "routeFile");
    addValue(tr("Folder"), QDir::toNativeSeparators(folder), "folder");
    addLine();
    addValue(tr("Event name"), event.name, "name");
    QLabel* orisEvent = addValue(tr("ORIS event"), QString(), "orisLink");
    if (const QString url = oris::eventUrl(event.orisId); !url.isEmpty()) {
        orisEvent->setTextFormat(Qt::RichText);
        orisEvent->setTextInteractionFlags(Qt::TextBrowserInteraction);
        orisEvent->setOpenExternalLinks(true);
        orisEvent->setText(QStringLiteral("<a href=\"%1\">ORIS %2</a>").arg(url, event.orisId));
        orisEvent->setToolTip(url);
    }
    addValue(tr("Date"), date, "date");
    addValue(tr("Location", "event"), event.location, "location");
    addValue(tr("Region"), event.region, "region");
    addValue(tr("Organiser"), event.organiser, "organiser");
    addValue(tr("Event level"), event.level, "level");
    addValue(tr("Discipline"), event.discipline, "discipline");
    addValue(tr("Category"), event.category, "category");
    addValue(tr("Map name"), event.mapName, "mapName");

    const int last = grid->rowCount();
    grid->setRowStretch(last, 1);
    auto* buttons = new QDialogButtonBox(this);
    auto* close = buttons->addButton(tr("Close"), QDialogButtonBox::RejectRole);
    close->setDefault(true);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    grid->addWidget(buttons, last + 1, 0, 1, 2);
}

}  // namespace fr::ui
