#include "core/importers/PolarProTrainerUtil.h"

#include "core/Foundation.h"
#include "core/importers/RouteImporterUtil.h"
#include "core/importers/XmlNode.h"

#include <QStringList>

#include <vector>

namespace fr::importers {

namespace {
const QString gpx11Ns = QStringLiteral("http://www.topografix.com/GPX/1/1");
}

bool PolarProTrainerUtil::isPolarProTrainerGPX(const XmlNode& root) {
    return root.hasAttribute(QStringLiteral("creator")) && root.attribute(QStringLiteral("creator")).contains(QStringLiteral("Polar ProTrainer"));
}

bool PolarProTrainerUtil::isPolarProTrainerGPXFile(const QString& fileName) {
    const XmlNodePtr root = XmlNode::parseFile(fileName);
    return isPolarProTrainerGPX(*root);
}

PolarProTrainerUtil::ValidationStatus PolarProTrainerUtil::getValidationStatus(const QString& timeString) {
    const int minute = getMinute(timeString);
    if (minute >= 60) return ValidationStatus::Invalid;
    if (minute % 10 != 0 || minute == 0) return ValidationStatus::Valid;
    return ValidationStatus::InvalidCandidate;
}

void PolarProTrainerUtil::correctPolarProTrainerGPX(XmlNode& root) {
    // "/gpx:gpx/gpx:trk/gpx:trkseg/gpx:trkpt/gpx:time"
    if (root.localName != QLatin1String("gpx") || root.namespaceUri != gpx11Ns) return;
    struct TimeEntry {
        XmlNode* timeNode;
        ValidationStatus validationStatus;
    };
    std::vector<TimeEntry> list;
    for (XmlNode* trk : root.childElements(gpx11Ns, QStringLiteral("trk")))
        for (XmlNode* trkseg : trk->childElements(gpx11Ns, QStringLiteral("trkseg")))
            for (XmlNode* trkpt : trkseg->childElements(gpx11Ns, QStringLiteral("trkpt")))
                for (XmlNode* time : trkpt->childElements(gpx11Ns, QStringLiteral("time")))
                    list.push_back({time, getValidationStatus(time->innerText())});

    const int count = static_cast<int>(list.size());
    // Forward pass: resolve candidates by looking at the next different minute.
    for (int i = 0; i < count; i++) {
        const TimeEntry& timeEntry = list[i];
        if (timeEntry.validationStatus != ValidationStatus::InvalidCandidate) continue;
        const int minute = getMinute(timeEntry.timeNode->innerText());
        for (int j = i + 1; j < count; j++) {
            const int nextMinute = getMinute(list[j].timeNode->innerText());
            if (nextMinute != minute) {
                const ValidationStatus status = nextMinute != minute + 1 ? ValidationStatus::Invalid : ValidationStatus::Valid;
                for (int k = i; k < j; k++) list[k].validationStatus = status;
                i = j - 1;
                break;
            }
        }
    }
    // Backward pass for the remaining candidates.
    for (int num = count - 1; num >= 0; num--) {
        const TimeEntry& timeEntry2 = list[num];
        if (timeEntry2.validationStatus != ValidationStatus::InvalidCandidate) continue;
        const int minute = getMinute(timeEntry2.timeNode->innerText());
        for (int num2 = num - 1; num2 >= 0; num2--) {
            const int previousMinute = getMinute(list[num2].timeNode->innerText());
            if (previousMinute != minute) {
                const ValidationStatus status = (previousMinute != minute - 1 && (previousMinute != 0 || minute != 59))
                                                    ? ValidationStatus::Invalid
                                                    : ValidationStatus::Valid;
                for (int num3 = num; num3 > num2; num3--) list[num3].validationStatus = status;
                num = num2 + 1;
                break;
            }
        }
    }
    for (auto& entry : list) {
        if (entry.validationStatus == ValidationStatus::Invalid) entry.timeNode->setInnerText(correctTimeString(entry.timeNode->innerText()));
    }
    // Times that went back almost a day: add a day.
    for (int m = 1; m < count; m++) {
        const auto dateTime = RouteImporterUtil::parseDateTimeToUtc(list[m - 1].timeNode->innerText());
        const auto dateTime2 = RouteImporterUtil::parseDateTimeToUtc(list[m].timeNode->innerText());
        if (!dateTime || !dateTime2) throw Exception(QStringLiteral("Invalid time in Polar ProTrainer GPX file."));
        if (dateTime2->addHours(23.0) < *dateTime && dateTime2->addHours(24.0) > *dateTime)
            list[m].timeNode->setInnerText(dateTime2->addHours(24.0).toUniversalTime().toIsoString(false));
    }
}

void PolarProTrainerUtil::correctPolarProTrainerGPXFile(const QString& inputFileName, const QString& outputFileName) {
    const XmlNodePtr root = XmlNode::parseFile(inputFileName);
    correctPolarProTrainerGPX(*root);
    XmlNode::save(*root, outputFileName);
}

int PolarProTrainerUtil::getMinute(const QString& timeString) {
    const QStringList array = timeString.split(':');
    if (array.size() < 2) throw Exception(QStringLiteral("Invalid time in Polar ProTrainer GPX file: %1").arg(timeString));
    bool ok = false;
    const int minute = array[1].trimmed().toInt(&ok);
    if (!ok) throw Exception(QStringLiteral("Invalid time in Polar ProTrainer GPX file: %1").arg(timeString));
    return minute;
}

QString PolarProTrainerUtil::correctTimeString(const QString& timeString) {
    QStringList array = timeString.split(':');
    array[1] = QStringLiteral("0") + array[1].left(1);
    return array.join(':');
}

}  // namespace fr::importers
