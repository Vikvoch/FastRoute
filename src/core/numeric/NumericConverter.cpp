#include "core/numeric/NumericConverter.h"

#include "core/Foundation.h"

#include <QLocale>

namespace fr::numeric {

QString formatN(double value, int decimals) {
    QString fmt = QStringLiteral("#,##0");
    if (decimals > 0) fmt += "." + QString(decimals, '0');
    return formatNumber(value, fmt);
}

std::optional<double> NumericConverter::toNumeric(const QString& s) const {
    QString t = s;
    t.remove(' ');
    bool ok = false;
    const double result = QLocale().toDouble(t.trimmed(), &ok);
    if (ok) return result;
    return std::nullopt;
}

QString NumericConverter::toString(std::optional<double> d) const {
    if (!d) return QString();
    return ((forceSign_ && *d > 0.0) ? QStringLiteral("+") : QString()) + formatN(*d, noOfDecimals_);
}

QString NumericConverter::toString(double d) const { return toString(std::optional<double>(d)); }

}  // namespace fr::numeric
