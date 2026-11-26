#include "core/numeric/TimeConverter.h"

#include <QRegularExpression>

#include <cmath>

namespace fr::numeric {

namespace {
// Convert.ToInt32(string): throws on failure -> nullopt here.
std::optional<int> toInt32(const QString& s) {
    bool ok = false;
    const int v = s.trimmed().toInt(&ok, 10);
    if (!ok) return std::nullopt;
    return v;
}

// long.ToString("d<digits>")
QString formatD(long long value, int digits) {
    QString s = QString::number(value < 0 ? -value : value).rightJustified(digits, QLatin1Char('0'));
    return value < 0 ? QStringLiteral("-") + s : s;
}
}  // namespace

TimeConverter::TimeConverter(TimeConverterType type) : type_(type) { setNoOfDecimals(0); }

std::optional<double> TimeConverter::toNumeric(const QString& s) const {
    static const QRegularExpression separators(QStringLiteral("[.:,]"));
    const QStringList parts = s.split(separators);
    int factor = 0;
    switch (type_) {
        case TimeConverterType::ElapsedTime: factor = 1; break;
        case TimeConverterType::TimeOfDay: factor = 60; break;
    }
    std::vector<int> v;
    if (parts.size() < 1 || parts.size() > 3) return std::nullopt;
    for (const QString& p : parts) {
        const auto i = toInt32(p);
        if (!i) return std::nullopt;
        v.push_back(*i);
    }
    switch (parts.size()) {
        case 1: return static_cast<double>(factor * 60 * v[0]);
        case 2: return static_cast<double>(factor * 60 * v[0] + factor * v[1]);
        case 3: return static_cast<double>(3600 * v[0] + 60 * v[1] + v[2]);
        default: return std::nullopt;
    }
}

QString TimeConverter::toString(std::optional<double> d) const {
    if (!d) return QString();
    const long long num = static_cast<long long>(*d);
    const QString secondsFormat = "00" + (noOfDecimals() == 0 ? QString() : "." + QString(noOfDecimals(), '0'));
    const double step = std::pow(10.0, -noOfDecimals());
    const double flooredValue = std::floor(*d / step) * step;
    const QString seconds = formatNumber(std::fmod(flooredValue, 60.0), secondsFormat);
    switch (type_) {
        case TimeConverterType::ElapsedTime:
            if (num < 3600) return formatD(num / 60, 1) + ":" + seconds;
            return formatD(num / 3600, 1) + ":" + formatD(num / 60 % 60, 2) + ":" + seconds;
        case TimeConverterType::TimeOfDay:
            return formatD(num / 3600 % 24, 1) + ":" + formatD(num / 60 % 60, 2) + ":" + seconds;
    }
    return QString();
}

QString TimeConverter::toString(double d) const { return toString(std::optional<double>(d)); }

QString TimeConverter::toString(const DateTime& dt) const {
    const DateTime local = dt.toLocalTime();
    return toString(std::optional<double>(local.subtract(local.date()).totalSeconds()));
}

QString TimeConverter::toString(const TimeSpan& ts) const { return toString(std::optional<double>(ts.totalSeconds())); }

}  // namespace fr::numeric
