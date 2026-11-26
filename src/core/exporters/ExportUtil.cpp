#include "core/exporters/ExportUtil.h"

namespace fr::exporters::detail {

QString netDouble(double d) {
    if (std::isnan(d)) return QStringLiteral("NaN");
    if (std::isinf(d)) return d > 0 ? QStringLiteral("Infinity") : QStringLiteral("-Infinity");
    QString s = QString::number(d, 'g', 15);
    const int e = s.indexOf('e');
    if (e >= 0) {
        // Qt: 1e-05 / 1.5e+20 -> .NET: 1E-05 / 1.5E+20
        QString mant = s.left(e);
        QString exp = s.mid(e + 1);
        const QChar sign = exp[0];
        exp = exp.mid(1);
        while (exp.size() < 2) exp.prepend('0');
        s = mant + 'E' + sign + exp;
    }
    return s;
}

QString netDecimal(double d) {
    // 15 significant digits, fixed notation, trailing zeros removed.
    if (d == 0.0) return QStringLiteral("0");
    const int exponent = static_cast<int>(std::floor(std::log10(std::abs(d))));
    const int decimals = std::max(0, 14 - exponent);
    QString s = QString::number(d, 'f', std::min(decimals, 28));
    if (s.contains('.')) {
        while (s.endsWith('0')) s.chop(1);
        if (s.endsWith('.')) s.chop(1);
    }
    if (s == QLatin1String("-0")) s = QStringLiteral("0");
    return s;
}

namespace {
QString baseString(const DateTime& t) {
    return QString("%1-%2-%3T%4:%5:%6")
        .arg(t.year(), 4, 10, QChar('0'))
        .arg(t.month(), 2, 10, QChar('0'))
        .arg(t.day(), 2, 10, QChar('0'))
        .arg(t.hour(), 2, 10, QChar('0'))
        .arg(t.minute(), 2, 10, QChar('0'))
        .arg(t.second(), 2, 10, QChar('0'));
}
QString trimmedFraction(const DateTime& t) {
    const int64_t frac = t.ticks() % TimeSpan::TicksPerSecond;
    QString f = QString("%1").arg(frac, 7, 10, QChar('0'));
    while (f.endsWith('0')) f.chop(1);
    return f.isEmpty() ? QString() : "." + f;
}
}  // namespace

QString xmlDateTime(const DateTime& dt) {
    DateTime t = dt;
    QString suffix;
    if (dt.kind() == DateTimeKind::Utc) suffix = QStringLiteral("Z");
    else if (dt.kind() == DateTimeKind::Local) {
        // FastRoute: written as UTC (the original writes the local offset)
        t = dt.toUniversalTime();
        suffix = QStringLiteral("Z");
    }
    return baseString(t) + trimmedFraction(t) + suffix;
}

QString isoTimeWithTrimmedFraction(const DateTime& time) { return baseString(time) + trimmedFraction(time) + "Z"; }

QString isoTimeSecondsZ(const DateTime& time) { return baseString(time) + "Z"; }

}  // namespace fr::exporters::detail
