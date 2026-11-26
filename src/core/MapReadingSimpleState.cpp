#include "core/MapReadingSimpleState.h"

#include "core/Foundation.h"

namespace fr {

void MapReadingSimpleState::fromString(const QString& s) {
    // bool.TryParse: case-insensitive "True"/"False", surrounding whitespace allowed.
    const QString t = s.trimmed();
    if (t.compare(QStringLiteral("true"), Qt::CaseInsensitive) == 0)
        value_ = true;
    else if (t.compare(QStringLiteral("false"), Qt::CaseInsensitive) == 0)
        value_ = false;
}

double MapReadingSimpleState::toDouble(const IUnitPtr& u0, double d0, const IUnitPtr& u1, double d1) const {
    const auto* s0 = dynamic_cast<const MapReadingSimpleState*>(u0.get());
    const auto* s1 = dynamic_cast<const MapReadingSimpleState*>(u1.get());
    if (s0 == nullptr || s1 == nullptr) throw Exception(QStringLiteral("Value does not fall within the expected range."));
    if (s0->value() == s1->value()) return d0;
    // Integer division, like the original.
    return d0 + static_cast<double>(((value_ ? 1 : 0) - (s0->value() ? 1 : 0)) / ((s1->value() ? 1 : 0) - (s0->value() ? 1 : 0))) * (d1 - d0);
}

int MapReadingSimpleState::compareTo(const IUnitPtr& other) const {
    if (const auto* o = dynamic_cast<const MapReadingSimpleState*>(other.get())) return detail::compareValues(value_, o->value());
    throw Exception(QStringLiteral("Value does not fall within the expected range."));
}

}  // namespace fr
