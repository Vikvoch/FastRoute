#include "core/numeric/IntConverter.h"

namespace fr::numeric {

std::optional<double> IntConverter::toNumeric(const QString& s) const {
    QString t = s;
    t.remove(' ');
    bool ok = false;
    const int result = t.trimmed().toInt(&ok, 10);
    if (ok) return static_cast<double>(result);
    return std::nullopt;
}

QString IntConverter::toString(std::optional<double> d) const {
    if (!d) return QString();
    return formatN(static_cast<double>(static_cast<int>(*d)), 0);
}

QString IntConverter::toString(double d) const { return toString(std::optional<double>(d)); }

}  // namespace fr::numeric
