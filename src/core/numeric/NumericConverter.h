// Port of QuickRoute.BusinessEntities.Numeric.NumericConverter.
#pragma once

#include "core/Fwd.h"

#include <QString>

#include <optional>

namespace fr::numeric {

class NumericConverter {
public:
    virtual ~NumericConverter() = default;

    int noOfDecimals() const { return noOfDecimals_; }
    void setNoOfDecimals(int v) { noOfDecimals_ = v < 0 ? 0 : v; }
    bool forceSign() const { return forceSign_; }
    void setForceSign(bool v) { forceSign_ = v; }

    // double.TryParse (current culture) after removing spaces; nullopt on failure.
    virtual std::optional<double> toNumeric(const QString& s) const;
    // d.ToString("n" + noOfDecimals) with optional "+" sign; null QString for nullopt.
    virtual QString toString(std::optional<double> d) const;
    virtual QString toString(double d) const;

protected:
    int noOfDecimals_ = 1;
    bool forceSign_ = false;
};

// .NET "n<decimals>" standard numeric format (group separators, rounding half away from zero).
QString formatN(double value, int decimals);

}  // namespace fr::numeric
