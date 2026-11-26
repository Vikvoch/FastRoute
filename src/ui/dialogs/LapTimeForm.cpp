#include "ui/dialogs/LapTimeForm.h"

#include <QDateTime>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

namespace fr::ui {

namespace {

// DateTime.TryParse (current culture) approximation: tries the locale's date/time formats and ISO 8601.
std::optional<QDateTime> tryParseDateTime(const QString& text) {
    const QString s = text.trimmed();
    if (s.isEmpty()) return std::nullopt;
    const QLocale locales[] = {QLocale::system(), QLocale()};
    for (const QLocale& loc : locales) {
        for (auto f : {QLocale::ShortFormat, QLocale::LongFormat, QLocale::NarrowFormat}) {
            QDateTime dt = loc.toDateTime(s, f);
            if (dt.isValid()) return dt;
            // short date + long time (the "G" pattern used by FormatTime)
            dt = loc.toDateTime(s, loc.dateFormat(QLocale::ShortFormat) + QLatin1Char(' ') + loc.timeFormat(QLocale::LongFormat));
            if (dt.isValid()) return dt;
            dt = loc.toDateTime(s, loc.dateFormat(QLocale::ShortFormat) + QLatin1Char(' ') + loc.timeFormat(QLocale::ShortFormat));
            if (dt.isValid()) return dt;
        }
    }
    for (const char* f : {"yyyy-MM-dd HH:mm:ss", "yyyy-MM-dd H:mm:ss", "yyyy-MM-dd HH:mm", "yyyy-MM-dd H:mm", "yyyy-MM-dd"}) {
        const QDateTime dt = QDateTime::fromString(s, QString::fromLatin1(f));
        if (dt.isValid()) return dt;
    }
    QDateTime dt = QDateTime::fromString(s, Qt::ISODateWithMs);
    if (dt.isValid()) return dt;
    return std::nullopt;
}

}  // namespace

LapTimeForm::LapTimeForm(QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("Add split time"));
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

    timeLabel_ = new QLabel(tr("&Time:"), this);
    timeTextbox_ = new QLineEdit(this);
    timeTextbox_->setMinimumWidth(156);
    timeLabel_->setBuddy(timeTextbox_);
    ok_ = new QPushButton(tr("OK"), this);
    cancel_ = new QPushButton(tr("Cancel"), this);
    ok_->setDefault(true);

    auto* buttons = new QHBoxLayout();
    buttons->addWidget(ok_);
    buttons->addWidget(cancel_);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(12, 9, 12, 12);
    root->setSpacing(3);
    root->addWidget(timeLabel_);
    root->addWidget(timeTextbox_);
    root->addSpacing(9);
    root->addLayout(buttons);

    setTabOrder(timeTextbox_, ok_);
    setTabOrder(ok_, cancel_);

    connect(ok_, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancel_, &QPushButton::clicked, this, &QDialog::reject);
    timeTextbox_->installEventFilter(this);
    setFixedSize(sizeHint().expandedTo(QSize(183, 92)));
}

void LapTimeForm::setInitialTime(const DateTime& v) {
    initialTime_ = v;
    timeTextbox_->setText(formatTime(initialTime_.toLocalTime(), false));
}

DateTime LapTimeForm::time() const { return parseTime(timeTextbox_->text(), initialTime_); }

QString LapTimeForm::formatTime(const DateTime& time, bool includeDate) {
    const QString text = includeDate ? time.toString() : time.toLongTimeString();
    QString fraction = QStringLiteral(".") + QString::number(time.ticks() % TimeSpan::TicksPerSecond).rightJustified(7, QLatin1Char('0'));
    while (fraction.endsWith(QLatin1Char('0'))) fraction.chop(1);
    while (fraction.endsWith(QLatin1Char('.'))) fraction.chop(1);
    return text + fraction;
}

std::optional<TimeSpan> LapTimeForm::tryParseTimeSpan(const QString& text) {
    QString s = text.trimmed();
    bool negative = false;
    if (s.startsWith(QLatin1Char('-'))) {
        negative = true;
        s = s.mid(1);
    }
    if (s.isEmpty()) return std::nullopt;
    const QStringList parts = s.split(QLatin1Char(':'));
    std::vector<qint64> values;
    for (const QString& p : parts) {
        if (p.isEmpty() || p.size() > 8) return std::nullopt;
        for (QChar c : p)
            if (!c.isDigit()) return std::nullopt;
        values.push_back(p.toLongLong());
    }
    qint64 d = 0, h = 0, m = 0, sec = 0;
    switch (values.size()) {
        case 1: d = values[0]; break;
        case 2: h = values[0]; m = values[1]; break;
        case 3: h = values[0]; m = values[1]; sec = values[2]; break;
        case 4: d = values[0]; h = values[1]; m = values[2]; sec = values[3]; break;
        default: return std::nullopt;
    }
    if (d > 10675199 || h > 23 || m > 59 || sec > 59) return std::nullopt;
    const qint64 ticks = d * TimeSpan::TicksPerDay + h * TimeSpan::TicksPerHour + m * TimeSpan::TicksPerMinute + sec * TimeSpan::TicksPerSecond;
    return TimeSpan(negative ? -ticks : ticks);
}

DateTime LapTimeForm::parseTime(const QString& input, const DateTime& initialTime) {
    // FastRoute: the original replaced '.', ',' and ':' with the culture's time separator; ':' is used here.
    QString text = input;
    const QString timeSeparator = QStringLiteral(":");
    text.replace(QLatin1Char('.'), timeSeparator);
    text.replace(QLatin1Char(','), timeSeparator);
    text.replace(QLatin1Char(':'), timeSeparator);
    if (const auto result = tryParseTimeSpan(text)) {
        return DateTime(initialTime.date().addSeconds(result->totalSeconds()).ticks(), DateTimeKind::Local).toUniversalTime();
    }
    if (const auto result2 = tryParseDateTime(text)) {
        // DateTime.TryParse returns an unspecified-kind time, which ToUniversalTime treats as local.
        const QDateTime& q = *result2;
        const DateTime local = DateTime::fromQDateTime(q.timeSpec() == Qt::LocalTime ? q : q.toLocalTime());
        return DateTime(local.ticks(), DateTimeKind::Local).toUniversalTime();
    }
    return initialTime.toUniversalTime();
}

bool LapTimeForm::eventFilter(QObject* watched, QEvent* event) {
    if (watched == timeTextbox_) {
        if (event->type() == QEvent::FocusIn) {
            QTimer::singleShot(0, timeTextbox_, [this] { timeTextbox_->selectAll(); });
        } else if (event->type() == QEvent::FocusOut) {
            const DateTime t = time();
            timeTextbox_->setText(formatTime(t.toLocalTime(), t.date() != initialTime_.date()));
        }
    }
    return QDialog::eventFilter(watched, event);
}

}  // namespace fr::ui
