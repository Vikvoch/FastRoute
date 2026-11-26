// Port of QuickRoute.BusinessEntities.ElapsedTime (value in seconds).
#pragma once

#include "core/Foundation.h"
#include "core/Fwd.h"
#include "core/IUnit.h"

namespace fr {

class ElapsedTime : public IUnit {
public:
    ElapsedTime() = default;
    explicit ElapsedTime(double value) : value_(value) {}

    double value() const { return value_; }
    void setValue(double v) { value_ = v; }

    QVariant valueAsObject() const override { return QVariant(value_); }
    void setValueAsObject(const QVariant& value) override { value_ = value.toDouble(); }

    TimeSpan toTimeSpan() const;
    QString toString() const override;  // m:ss or h:mm:ss
    void fromString(const QString& s) override;
    double toDouble(const IUnitPtr& u0, double d0, const IUnitPtr& u1, double d1) const override;
    // Quirk of the original: only accepts TimeOfDay instances.
    int compareTo(const IUnitPtr& other) const override;

    static ScalePtr createScale(double minValue, double maxValue, int maxNoOfMarkers, bool adjustStartAndEndValues);

private:
    double value_ = 0.0;
};

}  // namespace fr
