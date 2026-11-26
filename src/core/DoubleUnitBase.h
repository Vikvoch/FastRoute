// Port of QuickRoute.BusinessEntities.DoubleUnitBase and its trivial subclasses Altitude, Distance, HeartRate
// (those live in their own headers).
#pragma once

#include "core/Fwd.h"
#include "core/IUnit.h"

namespace fr {

class DoubleUnitBase : public IUnit {
public:
    DoubleUnitBase() = default;
    explicit DoubleUnitBase(double value) : value_(value) {}

    double value() const { return value_; }
    void setValue(double v) { value_ = v; }

    QVariant valueAsObject() const override { return QVariant(value_); }
    void setValueAsObject(const QVariant& value) override { value_ = value.toDouble(); }

    QString toString() const override;
    void fromString(const QString& s) override;
    // Note: like the original, these require the other units to be Distance instances.
    double toDouble(const IUnitPtr& u0, double d0, const IUnitPtr& u1, double d1) const override;
    int compareTo(const IUnitPtr& other) const override;

    static ScalePtr createScale(double minValue, double maxValue, int maxNoOfMarkers, bool adjustStartAndEndValues);

private:
    double value_ = 0.0;
};

}  // namespace fr
