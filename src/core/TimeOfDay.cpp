#include "core/TimeOfDay.h"

#include "core/ElapsedTime.h"
#include "core/Scale.h"

#include <QDateTime>

namespace fr {

QVariant TimeOfDay::valueAsObject() const { return QVariant(static_cast<qlonglong>(value_.ticks())); }

void TimeOfDay::setValueAsObject(const QVariant& value) {
    if (value.metaType() == QMetaType::fromType<QDateTime>())
        value_ = DateTime::fromQDateTime(value.toDateTime());
    else
        value_ = DateTime(static_cast<int64_t>(value.toLongLong()));
}

QString TimeOfDay::toString() const {
    const int seconds = static_cast<int>(value_.subtract(value_.date()).totalSeconds());
    return detail::formatIntD(seconds / 3600, 1) + QStringLiteral(":") + detail::formatIntD(seconds / 60 % 60, 2) + QStringLiteral(":") +
           detail::formatIntD(seconds % 60, 2);
}

void TimeOfDay::fromString(const QString& s) {
    // QuickRoute quirk: the original parses the parts and then calls new DateTime(0, 0, 0, hour, minute, second),
    // which always throws (year 0 is invalid); the exception is swallowed and Value becomes default(DateTime).
    Q_UNUSED(s);
    value_ = DateTime();
}

double TimeOfDay::toDouble(const IUnitPtr& u0, double d0, const IUnitPtr& u1, double d1) const {
    const auto* t0 = dynamic_cast<const TimeOfDay*>(u0.get());
    const auto* t1 = dynamic_cast<const TimeOfDay*>(u1.get());
    if (t0 == nullptr || t1 == nullptr) throw Exception(QStringLiteral("Value does not fall within the expected range."));
    if (t0->value().ticks() == t1->value().ticks()) return d0;
    return d0 + static_cast<double>(value_.ticks() - t0->value().ticks()) / static_cast<double>(t1->value().ticks() - t0->value().ticks()) *
                    (d1 - d0);
}

int TimeOfDay::compareTo(const IUnitPtr& other) const {
    if (const auto* timeOfDay = dynamic_cast<const TimeOfDay*>(other.get())) return detail::compareValues(value_.ticks(), timeOfDay->value().ticks());
    throw Exception(QStringLiteral("Value does not fall within the expected range."));
}

ScalePtr TimeOfDay::createScale(const DateTime& minValue, const DateTime& maxValue, int maxNoOfMarkers, bool adjustStartAndEndValues) {
    ScalePtr scale = ElapsedTime::createScale(dateTimeToDouble(minValue), dateTimeToDouble(maxValue), maxNoOfMarkers, adjustStartAndEndValues);
    scale->setStart(std::make_shared<TimeOfDay>(doubleToDateTime(std::static_pointer_cast<ElapsedTime>(scale->start())->value())));
    scale->setEnd(std::make_shared<TimeOfDay>(doubleToDateTime(std::static_pointer_cast<ElapsedTime>(scale->end())->value())));
    std::vector<IUnitPtr> markers;
    for (const auto& marker : scale->markers())
        markers.push_back(std::make_shared<TimeOfDay>(doubleToDateTime(std::static_pointer_cast<ElapsedTime>(marker)->value())));
    scale->setMarkers(markers);
    return scale;
}

double TimeOfDay::dateTimeToDouble(const DateTime& dt) { return static_cast<double>(dt.ticks()) / 10000000.0; }

DateTime TimeOfDay::doubleToDateTime(double d) { return DateTime(static_cast<int64_t>(d * 10000000.0)); }

}  // namespace fr
