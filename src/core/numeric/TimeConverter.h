// Port of QuickRoute.BusinessEntities.Numeric.TimeConverter.
#pragma once

#include "core/Foundation.h"
#include "core/numeric/NumericConverter.h"

namespace fr::numeric {

class TimeConverter : public NumericConverter {
public:
    enum class TimeConverterType : int { ElapsedTime = 0, TimeOfDay };

    explicit TimeConverter(TimeConverterType type);

    TimeConverterType type() const { return type_; }

    using NumericConverter::toString;

    // "m", "m:s", "h:m:s" (ElapsedTime) or "h", "h:m", "h:m:s" (TimeOfDay); separators . : ,
    std::optional<double> toNumeric(const QString& s) const override;
    QString toString(std::optional<double> d) const override;
    QString toString(double d) const override;
    // Local time of day.
    QString toString(const DateTime& dt) const;
    QString toString(const TimeSpan& ts) const;

private:
    TimeConverterType type_;
};

}  // namespace fr::numeric
