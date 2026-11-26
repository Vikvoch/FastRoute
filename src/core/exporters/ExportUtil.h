// Internal formatting helpers shared by the exporters (.NET invariant number / date formats).
#pragma once

#include "core/Foundation.h"

#include <QString>

namespace fr::exporters::detail {

// double.ToString(NumberFormatInfo{NumberDecimalSeparator="."}) - .NET "G" (15 significant digits).
QString netDouble(double d);
// XmlConvert.ToString((decimal)d): decimal conversion (15 significant digits), never in exponent notation.
QString netDecimal(double d);
// XmlSerializer xs:dateTime (RoundtripKind): yyyy-MM-ddTHH:mm:ss[.FFFFFFF][Z]
QString xmlDateTime(const DateTime& dt);
// time.ToString("yyyy-MM-ddTHH:mm:ss") + ".fffffff" trimmed + "Z" (KmlExporter.FormatTime / RouteDataExporter)
QString isoTimeWithTrimmedFraction(const DateTime& time);
// time.ToString("yyyy-MM-ddTHH:mm:ssZ") (literal Z, no conversion)
QString isoTimeSecondsZ(const DateTime& time);

}  // namespace fr::exporters::detail
