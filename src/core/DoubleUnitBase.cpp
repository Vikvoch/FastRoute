#include "core/DoubleUnitBase.h"

#include "core/Distance.h"
#include "core/Foundation.h"
#include "core/Scale.h"

#include <QLocale>

#include <cmath>
#include <limits>

namespace fr {

namespace detail {

QString formatIntD(int value, int digits) {
    const qint64 v = value;
    QString s = QString::number(v < 0 ? -v : v).rightJustified(digits, QLatin1Char('0'));
    return v < 0 ? QStringLiteral("-") + s : s;
}

QString formatDoubleGeneral(double value) {
    QLocale locale;
    locale.setNumberOptions(QLocale::OmitGroupSeparator);
    return locale.toString(value, 'g', 15);
}

}  // namespace detail

QString DoubleUnitBase::toString() const { return detail::formatDoubleGeneral(value_); }

void DoubleUnitBase::fromString(const QString& s) {
    bool ok = false;
    const double result = QLocale().toDouble(s.trimmed(), &ok);
    if (ok) value_ = result;
}

double DoubleUnitBase::toDouble(const IUnitPtr& u0, double d0, const IUnitPtr& u1, double d1) const {
    const auto* distance0 = dynamic_cast<const Distance*>(u0.get());
    const auto* distance1 = dynamic_cast<const Distance*>(u1.get());
    if (distance0 == nullptr || distance1 == nullptr) throw Exception(QStringLiteral("Value does not fall within the expected range."));
    if (distance0->value() == distance1->value()) return d0;
    return d0 + (value_ - distance0->value()) / (distance1->value() - distance0->value()) * (d1 - d0);
}

int DoubleUnitBase::compareTo(const IUnitPtr& other) const {
    if (const auto* distance = dynamic_cast<const Distance*>(other.get())) return detail::compareValues(value_, distance->value());
    throw Exception(QStringLiteral("Value does not fall within the expected range."));
}

ScalePtr DoubleUnitBase::createScale(double minValue, double maxValue, int maxNoOfMarkers, bool adjustStartAndEndValues) {
    auto scale = std::make_shared<Scale>();
    if (maxNoOfMarkers < 2) maxNoOfMarkers = 2;
    double range = std::abs(maxValue - minValue);
    if (range == 0.0) range = std::numeric_limits<double>::denorm_min();  // double.Epsilon
    const double rawStep = range / static_cast<double>(maxNoOfMarkers - 1);
    const int exponent = static_cast<int>(std::floor(std::log10(rawStep)));
    const double mantissa = rawStep / std::pow(10.0, exponent);
    const double step = (mantissa <= 2.0)   ? (2.0 * std::pow(10.0, exponent))
                        : !(mantissa <= 5.0) ? (10.0 * std::pow(10.0, exponent))
                                             : (5.0 * std::pow(10.0, exponent));
    double firstMarker;
    double lastMarker;
    if (adjustStartAndEndValues) {
        firstMarker = std::floor(minValue / step) * step;
        lastMarker = std::ceil(maxValue / step) * step;
        scale->setStart(std::make_shared<Distance>(firstMarker));
        scale->setEnd(std::make_shared<Distance>(lastMarker));
    } else {
        scale->setStart(std::make_shared<Distance>(minValue));
        scale->setEnd(std::make_shared<Distance>(maxValue));
        firstMarker = std::floor(minValue / step) * step;
        if (firstMarker < minValue) firstMarker += step;
        lastMarker = std::ceil(maxValue / step) * step;
        if (lastMarker > maxValue) lastMarker -= step;
    }
    scale->markers().clear();
    for (double marker = firstMarker; marker <= lastMarker; marker += step) scale->markers().push_back(std::make_shared<Distance>(marker));
    return scale;
}

}  // namespace fr
