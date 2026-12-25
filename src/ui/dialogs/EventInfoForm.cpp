#include "ui/dialogs/EventInfoForm.h"

#include "core/OrisEvents.h"

#include <QDialogButtonBox>
#include <QDir>
#include <QFrame>
#include <QGridLayout>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QUrl>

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
    QStringList type{event.training ? tr("Training") : tr("Race")};
    if (event.night) type << tr("Night");
    if (event.sport != QLatin1String("OB")) type << event.sport;
    addValue(tr("Type"), type.join(QStringLiteral(", ")), "type");
    QStringList map;
    if (!event.mapName.isEmpty()) map << event.mapName;
    if (event.mapScale) map << QStringLiteral("1:%1").arg(*event.mapScale);
    if (event.contourInterval) map << tr("contour interval") + QStringLiteral(" %1 m").arg(*event.contourInterval);
    addValue(tr("Map name"), map.join(QStringLiteral(", ")), "mapName");
    QStringList course;
    if (event.course.lengthKm) course << QLocale().toString(*event.course.lengthKm) + QStringLiteral(" km");
    if (event.course.climbM) course << QLocale().toString(*event.course.climbM) + QLatin1Char(' ') + tr("m climb");
    if (event.course.controls) course << QString::number(*event.course.controls) + QLatin1Char(' ') + tr("controls");
    addValue(tr("Course"), course.join(QStringLiteral(", ")), "course");
    const database::Result& r = event.result;
    QStringList result;
    if (r.place) {
        QString place = QString::number(*r.place);
        if (r.starters) place += QLatin1Char(' ') + tr("of", "place 7 of 31") + QLatin1Char(' ') + QString::number(*r.starters);
        result << place;
    }
    if (r.timeS) result << database::durationText(*r.timeS);
    if (r.lossS) result << QLatin1Char('+') + database::durationText(*r.lossS);
    if (!r.status.isEmpty()) result << r.status;
    addValue(tr("Result"), result.join(QStringLiteral(", ")), "result");
    QLabel* link = addValue(tr("Results link"), event.resultsUrl, "resultsUrl");
    if (const QUrl url(event.resultsUrl, QUrl::StrictMode); url.isValid() && url.scheme().startsWith(QLatin1String("http"))) {
        const QString escaped = url.toString(QUrl::FullyEncoded).toHtmlEscaped();
        link->setTextFormat(Qt::RichText);
        link->setTextInteractionFlags(Qt::TextBrowserInteraction);
        link->setOpenExternalLinks(true);
        link->setText(QStringLiteral("<a href=\"%1\">%1</a>").arg(escaped));
    }

    const int last = grid->rowCount();
    grid->setRowStretch(last, 1);
    auto* buttons = new QDialogButtonBox(this);
    auto* close = buttons->addButton(tr("Close"), QDialogButtonBox::RejectRole);
    close->setDefault(true);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    grid->addWidget(buttons, last + 1, 0, 1, 2);
}

}  // namespace fr::ui
