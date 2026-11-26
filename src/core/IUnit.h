// Port of QuickRoute.BusinessEntities.IUnit (abstract base class for unit values on graph axes).
#pragma once

#include "core/Fwd.h"

#include <QString>
#include <QVariant>

namespace fr {

class IUnit {
public:
    virtual ~IUnit() = default;

    // C# "object ValueAsObject { get; set; }"
    virtual QVariant valueAsObject() const = 0;
    virtual void setValueAsObject(const QVariant& value) = 0;

    virtual QString toString() const = 0;
    virtual void fromString(const QString& s) = 0;
    // Linear interpolation: maps this unit's value from [u0, u1] to [d0, d1]. Throws fr::Exception on unit mismatch.
    virtual double toDouble(const IUnitPtr& u0, double d0, const IUnitPtr& u1, double d1) const = 0;
    // Throws fr::Exception on unit mismatch (C# ArgumentException).
    virtual int compareTo(const IUnitPtr& other) const = 0;
};

namespace detail {
// .NET int.ToString("d<digits>") (minimum number of digits, sign in front).
QString formatIntD(int value, int digits);
// .NET Framework double.ToString() ("G", 15 significant digits, current culture, no group separators).
QString formatDoubleGeneral(double value);
template <typename T>
int compareValues(const T& a, const T& b) {
    return a < b ? -1 : (b < a ? 1 : 0);
}
}  // namespace detail

}  // namespace fr
