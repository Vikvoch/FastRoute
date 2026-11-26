#include "core/routeproperties/RouteProperty.h"

#include "core/numeric/NumericConverter.h"
#include "core/routeproperties/RoutePropertyCacheManager.h"

#include <QRegularExpression>

namespace fr::rp {

// ---------------------------------------------------------------------------
// value helpers
// ---------------------------------------------------------------------------
double toDouble(const RoutePropertyValue& v) {
    if (auto d = std::get_if<double>(&v)) return *d;
    if (auto i = std::get_if<int>(&v)) return *i;
    if (auto b = std::get_if<bool>(&v)) return *b ? 1.0 : 0.0;
    if (auto t = std::get_if<TimeSpan>(&v)) return t->totalSeconds();
    if (auto dt = std::get_if<DateTime>(&v)) return static_cast<double>(dt->ticks());
    return 0.0;
}

std::optional<double> toOptionalDouble(const RoutePropertyValue& v) {
    if (isNull(v)) return std::nullopt;
    return toDouble(v);
}

TimeSpan toTimeSpan(const RoutePropertyValue& v) {
    if (auto t = std::get_if<TimeSpan>(&v)) return *t;
    return TimeSpan();
}

std::optional<TimeSpan> toOptionalTimeSpan(const RoutePropertyValue& v) {
    if (auto t = std::get_if<TimeSpan>(&v)) return *t;
    return std::nullopt;
}

DateTime toDateTime(const RoutePropertyValue& v) {
    if (auto t = std::get_if<DateTime>(&v)) return *t;
    return DateTime();
}

int toInt(const RoutePropertyValue& v) {
    if (auto i = std::get_if<int>(&v)) return *i;
    return static_cast<int>(toDouble(v));
}

// ---------------------------------------------------------------------------
// formatting
// ---------------------------------------------------------------------------
namespace {
QString formatDoubleDefault(double d, const QString& spec) {
    if (spec.isEmpty()) {
        // double.ToString() ("G", 15 significant digits)
        QLocale loc;
        loc.setNumberOptions(QLocale::OmitGroupSeparator);
        if (std::isnan(d)) return QStringLiteral("NaN");
        if (std::isinf(d)) return d > 0 ? QStringLiteral("Infinity") : QStringLiteral("-Infinity");
        return loc.toString(d, 'g', 15);
    }
    const QChar c = spec[0].toLower();
    bool ok = true;
    const int decimals = spec.size() > 1 ? spec.mid(1).toInt(&ok) : 2;
    if (ok && (spec.size() == 1 || spec.mid(1).toInt() >= 0)) {
        if (c == 'n') return numeric::formatN(d, decimals);
        if (c == 'p') return numeric::formatN(d * 100.0, decimals) + QStringLiteral(" %");
        if (c == 'f') return QLocale().toString(d, 'f', decimals).remove(QLocale().groupSeparator());
    }
    return formatNumber(d, spec);
}
}  // namespace

QString formatValueDefault(const QString& spec, const RoutePropertyValue& arg) {
    if (isNull(arg)) return QString("");
    if (auto d = std::get_if<double>(&arg)) return formatDoubleDefault(*d, spec);
    if (auto i = std::get_if<int>(&arg)) {
        if (spec.isEmpty()) return QString::number(*i);
        return formatDoubleDefault(*i, spec);
    }
    if (auto b = std::get_if<bool>(&arg)) return *b ? QStringLiteral("True") : QStringLiteral("False");
    if (auto t = std::get_if<TimeSpan>(&arg)) return t->toString();
    if (auto dt = std::get_if<DateTime>(&arg)) return dt->toString();
    if (auto ll = std::get_if<LongLat>(&arg)) return ll->toString();
    return QString();
}

QString formatComposite(const IFormatProvider* provider, const QString& compositeFormat, const RoutePropertyValue& arg) {
    static const QRegularExpression re(R"(\{(\d+)(?::([^}]*))?\})");
    QString out;
    int last = 0;
    auto it = re.globalMatch(compositeFormat);
    while (it.hasNext()) {
        const auto m = it.next();
        out += compositeFormat.mid(last, m.capturedStart() - last);
        const QString spec = m.captured(2);  // null if no format part
        out += provider ? provider->format(spec, arg) : formatValueDefault(spec, arg);
        last = m.capturedEnd();
    }
    out += compositeFormat.mid(last);
    return out;
}

// ---------------------------------------------------------------------------
// RouteLocations
// ---------------------------------------------------------------------------
namespace {
int compareOpt(const OptPL& a, const OptPL& b) {
    if (!a && !b) return 0;
    if (!a) return -1;
    if (!b) return 1;
    return a->compareTo(*b);
}
}  // namespace

int RouteLocations::compareTo(const RouteLocations& other) const {
    if (location_ && !other.location_) return -1;
    if (!location_ && other.location_) return 1;
    if (location_ && other.location_) return location_->compareTo(*other.location_);
    const int num = start_->compareTo(*other.start_);
    if (num == 0) return end_->compareTo(*other.end_);
    return num;
}

bool RouteLocations::operator<(const RouteLocations& o) const {
    if (int c = compareOpt(start_, o.start_)) return c < 0;
    if (int c = compareOpt(end_, o.end_)) return c < 0;
    return compareOpt(location_, o.location_) < 0;
}

// ---------------------------------------------------------------------------
// RouteProperty
// ---------------------------------------------------------------------------
const RoutePropertyValue& RouteProperty::value() const {
    if (!calculated_) {
        const_cast<RouteProperty*>(this)->calculate();
        calculated_ = true;
    }
    return value_;
}

RoutePropertyPtr RouteProperty::getFromCache() const {
    if (!hasCache()) return nullptr;
    return cacheManager_->get(typeName(), locations_);
}

void RouteProperty::addToCache() {
    if (hasCache()) cacheManager_->add(shared_from_this());
}

bool RouteProperty::takeFromCache() {
    const RoutePropertyPtr fromCache = getFromCache();
    if (fromCache) {
        value_ = fromCache->value();
        return true;
    }
    return false;
}

int RouteProperty::compareTo(const RouteProperty* other) const {
    if (!other || other->typeName() != typeName()) return -1;
    const bool n0 = isNull(value());
    const bool n1 = isNull(other->value());
    if (n0 && !n1) return 1;
    if (!n0 && n1) return -1;
    if (n0 && n1) return 0;
    const double a = toDouble(value()), b = toDouble(other->value());
    return a < b ? -1 : (a > b ? 1 : 0);
}

int RouteProperty::compareTimeSpans(const RouteProperty* a, const RouteProperty* b) {
    const TimeSpan x = toTimeSpan(a->value()), y = toTimeSpan(b->value());
    return x < y ? -1 : (x > y ? 1 : 0);
}

int RouteProperty::compareNullableTimeSpansMax(const RouteProperty* a, const RouteProperty* b) {
    const TimeSpan maxValue(std::numeric_limits<int64_t>::max());
    const TimeSpan x = toOptionalTimeSpan(a->value()).value_or(maxValue);
    const TimeSpan y = toOptionalTimeSpan(b->value()).value_or(maxValue);
    return x < y ? -1 : (x > y ? 1 : 0);
}

int RouteProperty::compareNullableTimeSpansNullLast(const RouteProperty* a, const RouteProperty* b) {
    const auto x = toOptionalTimeSpan(a->value());
    const auto y = toOptionalTimeSpan(b->value());
    if (!x && !y) return 0;
    if (x && !y) return -1;
    if (!x && y) return 1;
    return *x < *y ? -1 : (*x > *y ? 1 : 0);
}

int RouteProperty::compareDoubles(const RouteProperty* a, const RouteProperty* b) {
    const double x = toDouble(a->value()), y = toDouble(b->value());
    // double.CompareTo: NaN is less than everything
    if (std::isnan(x) || std::isnan(y)) return std::isnan(x) ? (std::isnan(y) ? 0 : -1) : 1;
    return x < y ? -1 : (x > y ? 1 : 0);
}

// ---------------------------------------------------------------------------
// RoutePropertyCacheManager
// ---------------------------------------------------------------------------
void RoutePropertyCacheManager::add(const RoutePropertyPtr& routeProperty) {
    const QString type = routeProperty->typeName();
    cache_[type][routeProperty->locations()] = routeProperty;
    auto& last = lastAddedCache_[type];
    last.push_back(routeProperty);
    if (static_cast<int>(last.size()) > itemsInLastAddedCache) last.erase(last.begin());
}

RoutePropertyPtr RoutePropertyCacheManager::get(const QString& routePropertyType, const RouteLocations& locations) const {
    auto it = cache_.find(routePropertyType);
    if (it == cache_.end()) return nullptr;
    auto it2 = it->second.find(locations);
    if (it2 == it->second.end()) return nullptr;
    return it2->second;
}

RoutePropertyPtr RoutePropertyCacheManager::getClosest(const QString& routePropertyType, const RouteLocations& locations,
                                                       ParameterizedLocation::Direction direction) const {
    auto it = cache_.find(routePropertyType);
    if (it == cache_.end()) return nullptr;
    RoutePropertyPtr result;
    OptPL pl;
    using D = ParameterizedLocation::Direction;
    if (locations.isSpan()) {
        for (const auto& [key, prop] : it->second) {
            if (key.start() == locations.start() &&
                (!pl || (direction == D::Forward && *key.end() >= *locations.end() && *key.end() < *pl) ||
                 (direction == D::Backward && *key.end() <= *locations.end() && *key.end() > *pl))) {
                pl = key.end();
                result = prop;
            }
        }
    } else {
        for (const auto& [key, prop] : it->second) {
            if (!pl || (direction == D::Forward && *key.location() >= *locations.location() && *key.location() < *pl) ||
                (direction == D::Backward && *key.location() <= *locations.location() && *key.location() > *pl)) {
                pl = key.end();  // sic (original uses End here)
                result = prop;
            }
        }
    }
    return result;
}

RoutePropertyPtr RoutePropertyCacheManager::getLastAdded(const QString& routePropertyType, const RouteLocations& desiredLocations) const {
    auto it = lastAddedCache_.find(routePropertyType);
    if (it == lastAddedCache_.end()) return nullptr;
    const auto& list = it->second;
    if (desiredLocations.isSpan()) {
        for (int i = static_cast<int>(list.size()) - 1; i >= 0; i--) {
            if (list[static_cast<size_t>(i)]->locations().start() == desiredLocations.start()) return list[static_cast<size_t>(i)];
        }
        return nullptr;
    }
    return list.back();
}

}  // namespace fr::rp
