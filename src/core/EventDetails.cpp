#include "core/EventDetails.h"

#include <QJsonObject>
#include <QRegularExpression>

namespace fr::database {

namespace {

template <typename T>
QJsonValue optionalToJson(const std::optional<T>& v) {
    return v ? QJsonValue(*v) : QJsonValue();
}

std::optional<double> number(const QJsonObject& o, const char* key) {
    const QJsonValue v = o.value(QLatin1String(key));
    if (!v.isDouble() || v.toDouble() < 0.0) return std::nullopt;
    return v.toDouble();
}

std::optional<int> integer(const QJsonObject& o, const char* key) {
    const auto v = number(o, key);
    return v ? std::optional<int>(qRound(*v)) : std::nullopt;
}

}  // namespace

QJsonValue Course::toJson() const {
    if (isEmpty()) return QJsonValue();
    return QJsonObject{{"lengthKm", optionalToJson(lengthKm)}, {"climbM", optionalToJson(climbM)}, {"controls", optionalToJson(controls)}};
}

Course Course::fromJson(const QJsonValue& v) {
    const QJsonObject o = v.toObject();
    return {number(o, "lengthKm"), number(o, "climbM"), integer(o, "controls")};
}

QJsonValue Result::toJson() const {
    if (isEmpty()) return QJsonValue();
    return QJsonObject{{"place", optionalToJson(place)},
                       {"starters", optionalToJson(starters)},
                       {"timeS", optionalToJson(timeS)},
                       {"lossS", optionalToJson(lossS)},
                       {"status", status}};
}

Result Result::fromJson(const QJsonValue& v) {
    const QJsonObject o = v.toObject();
    return {integer(o, "place"), integer(o, "starters"), integer(o, "timeS"), integer(o, "lossS"), o.value("status").toString()};
}

std::optional<int> parseDuration(const QString& text) {
    static const QRegularExpression re(QStringLiteral("^(?:(\\d{1,2}):(?=\\d\\d:))?(\\d{1,4}):([0-5]\\d)$"));
    const auto m = re.match(text.trimmed());
    if (!m.hasMatch()) return std::nullopt;
    return m.captured(1).toInt() * 3600 + m.captured(2).toInt() * 60 + m.captured(3).toInt();
}

QString durationText(int seconds) {
    const QString rest = QStringLiteral(":%1").arg(seconds % 60, 2, 10, QLatin1Char('0'));
    const int hours = seconds / 3600, minutes = seconds / 60 % 60;
    if (hours == 0) return QString::number(minutes) + rest;
    return QStringLiteral("%1:%2").arg(hours).arg(minutes, 2, 10, QLatin1Char('0')) + rest;
}

}  // namespace fr::database
