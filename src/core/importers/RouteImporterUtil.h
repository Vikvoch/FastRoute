// Port of QuickRoute.BusinessEntities.Importers.RouteImporterUtil, plus FastRoute helpers shared by the
// importers (lenient .NET-like number/date parsing). gzip handling: see CompressedFile.
#pragma once

#include "core/Foundation.h"
#include "core/Fwd.h"

#include <QByteArray>
#include <QString>
#include <QStringList>

#include <optional>
#include <vector>

namespace fr::importers {

class RouteImporterUtil {
public:
    // elapsedTimes is modified (like the C# List<double> passed by reference).
    static LapCollectionPtr createLapsFromElapsedTimes(const DateTime& startTime, std::vector<double>& elapsedTimes,
                                                       const std::vector<RouteSegmentPtr>& routeSegments);

    // ---- FastRoute helpers -------------------------------------------------------------------------
    // DateTime.Parse(s) semantics: strings with a zone designator are converted to local time (Kind=Local),
    // strings without are returned as Unspecified. Accepts ISO 8601 and a few common textual formats.
    static std::optional<DateTime> parseDateTime(const QString& s);
    // DateTime.Parse(s).ToUniversalTime()
    static std::optional<DateTime> parseDateTimeToUtc(const QString& s);
    // XmlConvert.ToDateTime(s, RoundtripKind) (what XmlSerializer uses): zone -> Utc; none -> Unspecified.
    static std::optional<DateTime> parseXmlDateTime(const QString& s);
    // DateTime.ToString("yyyy-MM-dd HH:mm:ss")
    static QString formatSortableDateTime(const DateTime& dt);
    // TimeSpan.TryParse ("[-][d.]hh:mm[:ss[.fffffff]]")
    static std::optional<TimeSpan> parseTimeSpan(const QString& s);
    // Invariant-culture double parsing (XmlConvert.ToDouble / NumberStyles.Any + "." separator).
    static std::optional<double> parseDouble(const QString& s);
    // LocalizeDecimalString + double.TryParse/Convert.ToDouble: accepts both ',' and '.' as decimal separator.
    static std::optional<double> parseLocalizedDouble(const QString& s);
    // StreamReader.ReadLine() over the whole file (UTF-8, line breaks CR, LF or CRLF). Throws fr::Exception if
    // the file can't be opened.
    static QStringList readAllLines(const QString& fileName);
    // Reads the whole file. Throws fr::Exception if the file can't be opened.
    static QByteArray readAllBytes(const QString& fileName);

};

}  // namespace fr::importers
