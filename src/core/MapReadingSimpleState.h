// Port of QuickRoute.BusinessEntities.MapReadingSimpleState.
#pragma once

#include "core/Fwd.h"
#include "core/IUnit.h"

namespace fr {

class MapReadingSimpleState : public IUnit {
public:
    MapReadingSimpleState() = default;
    explicit MapReadingSimpleState(bool value) : value_(value) {}

    bool value() const { return value_; }
    void setValue(bool v) { value_ = v; }

    QVariant valueAsObject() const override { return QVariant(value_); }
    void setValueAsObject(const QVariant& value) override { value_ = value.toBool(); }

    QString toString() const override { return value_ ? QStringLiteral("True") : QStringLiteral("False"); }
    void fromString(const QString& s) override;
    double toDouble(const IUnitPtr& u0, double d0, const IUnitPtr& u1, double d1) const override;
    int compareTo(const IUnitPtr& other) const override;

private:
    bool value_ = false;
};


}  // namespace fr
