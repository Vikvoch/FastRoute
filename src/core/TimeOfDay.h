// Port of QuickRoute.BusinessEntities.TimeOfDay.
#pragma once

#include "core/Foundation.h"
#include "core/Fwd.h"
#include "core/IUnit.h"

namespace fr {

class TimeOfDay : public IUnit {
public:
    TimeOfDay() = default;
    explicit TimeOfDay(const DateTime& value) : value_(value) {}

    const DateTime& value() const { return value_; }
    void setValue(const DateTime& v) { value_ = v; }

    // The QVariant holds the DateTime ticks (qint64); setValueAsObject also accepts a QDateTime.
    QVariant valueAsObject() const override;
    void setValueAsObject(const QVariant& value) override;

    QString toString() const override;  // h:mm:ss
    void fromString(const QString& s) override;
    double toDouble(const IUnitPtr& u0, double d0, const IUnitPtr& u1, double d1) const override;
    int compareTo(const IUnitPtr& other) const override;

    static ScalePtr createScale(const DateTime& minValue, const DateTime& maxValue, int maxNoOfMarkers, bool adjustStartAndEndValues);

private:
    static double dateTimeToDouble(const DateTime& dt);
    static DateTime doubleToDateTime(double d);

    DateTime value_;
};

}  // namespace fr
