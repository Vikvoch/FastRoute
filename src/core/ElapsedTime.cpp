#include "core/ElapsedTime.h"

#include "core/Scale.h"
#include "core/TimeOfDay.h"

#include <QRegularExpression>

#include <cmath>
#include <limits>

namespace fr {

namespace {
// Convert.ToInt32(string): throws on failure; we report failure through ok.
int parseInt32(const QString& s, bool& ok) {
    const int v = s.trimmed().toInt(&ok);
    return v;
}
}  // namespace

TimeSpan ElapsedTime::toTimeSpan() const {
    // Convert.ToInt64(double) rounds to nearest, ties to even.
    return TimeSpan(static_cast<int64_t>(std::nearbyint(10000000.0 * value_)));
}

QString ElapsedTime::toString() const {
    const int seconds = static_cast<int>(value_);
    if (seconds < 3600) return detail::formatIntD(seconds / 60 % 60, 1) + QStringLiteral(":") + detail::formatIntD(seconds % 60, 2);
    return detail::formatIntD(seconds / 3600, 1) + QStringLiteral(":") + detail::formatIntD(seconds / 60 % 60, 2) + QStringLiteral(":") +
           detail::formatIntD(seconds % 60, 2);
}

void ElapsedTime::fromString(const QString& s) {
    static const QRegularExpression separators(QStringLiteral("[.:,]"));
    const QStringList parts = s.split(separators);
    int hours = 0;
    int minutes = 0;
    int seconds = 0;
    bool ok = true;
    switch (parts.size()) {
        case 1: seconds = parseInt32(parts[0], ok); break;
        case 2: {
            bool ok2 = true;
            minutes = parseInt32(parts[0], ok);
            seconds = parseInt32(parts[1], ok2);
            ok = ok && ok2;
            break;
        }
        case 3: {
            bool ok2 = true;
            bool ok3 = true;
            hours = parseInt32(parts[0], ok);
            minutes = parseInt32(parts[1], ok2);
            seconds = parseInt32(parts[2], ok3);
            ok = ok && ok2 && ok3;
            break;
        }
        default: break;
    }
    if (!ok) {
        value_ = 0.0;
        return;
    }
    value_ = TimeSpan(hours, minutes, seconds).totalSeconds();
}

double ElapsedTime::toDouble(const IUnitPtr& u0, double d0, const IUnitPtr& u1, double d1) const {
    const auto* e0 = dynamic_cast<const ElapsedTime*>(u0.get());
    const auto* e1 = dynamic_cast<const ElapsedTime*>(u1.get());
    if (e0 == nullptr || e1 == nullptr) throw Exception(QStringLiteral("Value does not fall within the expected range."));
    if (e0->value() == e1->value()) return d0;
    return d0 + (value_ - e0->value()) / (e1->value() - e0->value()) * (d1 - d0);
}

int ElapsedTime::compareTo(const IUnitPtr& other) const {
    // QuickRoute quirk: the original only accepts a TimeOfDay and then calls double.CompareTo(object) with a boxed
    // DateTime, which throws ArgumentException ("Object must be of type Double"). So this always throws.
    if (dynamic_cast<const TimeOfDay*>(other.get()) != nullptr) throw Exception(QStringLiteral("Object must be of type Double."));
    throw Exception(QStringLiteral("Value does not fall within the expected range."));
}

ScalePtr ElapsedTime::createScale(double minValue, double maxValue, int maxNoOfMarkers, bool adjustStartAndEndValues) {
    static const double steps[21] = {0.01, 0.02, 0.05, 0.1,    0.2,    0.5,    1.0,     2.0,     5.0,     15.0,   30.0,
                                     60.0, 120.0, 300.0, 900.0, 1800.0, 3600.0, 7200.0, 21600.0, 43200.0, 86400.0};
    auto scale = std::make_shared<Scale>();
    if (maxNoOfMarkers < 2) maxNoOfMarkers = 2;
    double range = std::abs(maxValue - minValue);
    if (range == 0.0) range = std::numeric_limits<double>::denorm_min();
    const double rawStep = range / static_cast<double>(maxNoOfMarkers - 1);
    double step = steps[20];
    for (double candidate : steps) {
        if (rawStep < candidate) {
            step = candidate;
            break;
        }
    }
    double firstMarker;
    double lastMarker;
    if (adjustStartAndEndValues) {
        firstMarker = std::floor(minValue / step) * step;
        lastMarker = std::ceil(maxValue / step) * step;
        scale->setStart(std::make_shared<ElapsedTime>(firstMarker));
        scale->setEnd(std::make_shared<ElapsedTime>(lastMarker));
    } else {
        scale->setStart(std::make_shared<ElapsedTime>(minValue));
        scale->setEnd(std::make_shared<ElapsedTime>(maxValue));
        firstMarker = std::floor(minValue / step) * step;
        if (firstMarker < minValue) firstMarker += step;
        lastMarker = std::ceil(maxValue / step) * step;
        if (lastMarker > maxValue) lastMarker -= step;
    }
    scale->markers().clear();
    for (double marker = firstMarker; marker <= lastMarker; marker += step) scale->markers().push_back(std::make_shared<ElapsedTime>(marker));
    return scale;
}

}  // namespace fr
