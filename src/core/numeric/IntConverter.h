// Port of QuickRoute.BusinessEntities.Numeric.IntConverter.
#pragma once

#include "core/numeric/NumericConverter.h"

namespace fr::numeric {

class IntConverter : public NumericConverter {
public:
    using NumericConverter::toString;

    // int.TryParse after removing spaces.
    std::optional<double> toNumeric(const QString& s) const override;
    // ((int)d).ToString("n0")
    QString toString(std::optional<double> d) const override;
    QString toString(double d) const override;
};

}  // namespace fr::numeric
