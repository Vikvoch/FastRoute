// Port of QuickRoute.BusinessEntities.Importers.Polar.ProTrainer.PolarProTrainerUtil.
// Polar ProTrainer writes GPX files where the minute part of some times lacks its leading zero
// (e.g. "10:5:00" written as "10:50:00"); this class detects and corrects them.
#pragma once

#include <QString>

namespace fr::importers {

class XmlNode;

class PolarProTrainerUtil {
public:
    static bool isPolarProTrainerGPXFile(const QString& fileName);
    static void correctPolarProTrainerGPXFile(const QString& inputFileName, const QString& outputFileName);

    // FastRoute: in-memory variants working on a parsed document (root element).
    static bool isPolarProTrainerGPX(const XmlNode& root);
    static void correctPolarProTrainerGPX(XmlNode& root);

private:
    enum class ValidationStatus { Valid, InvalidCandidate, Invalid };
    static ValidationStatus getValidationStatus(const QString& timeString);
    static int getMinute(const QString& timeString);
    static QString correctTimeString(const QString& timeString);
};

}  // namespace fr::importers
