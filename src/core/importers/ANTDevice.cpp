#include "core/importers/ANTDevice.h"

#include "core/Foundation.h"
#include "core/importers/HistoryItem.h"
#include "core/importers/XmlNode.h"

#include <QDir>

namespace fr::importers {

ANTDevice::ANTDevice(const QString& path) {
    const QString deviceNs = QStringLiteral("http://www.garmin.com/xmlschemas/GarminDevice/v2");
    const XmlNodePtr device = XmlNode::parseFile(path + QStringLiteral("GarminDevice.XML"));
    if (device->localName != QLatin1String("Device") || device->namespaceUri != deviceNs) throw Exception(QStringLiteral("Invalid GarminDevice.XML"));
    const XmlNode* idNode = device->child(deviceNs, QStringLiteral("Id"));
    const XmlNode* displayNameNode = device->child(deviceNs, QStringLiteral("DisplayName"));
    if (!idNode || !displayNameNode) throw Exception(QStringLiteral("Invalid GarminDevice.XML"));
    id_ = idNode->innerText();
    displayName_ = displayNameNode->innerText();

    const QString tcxNs = QStringLiteral("http://www.garmin.com/xmlschemas/TrainingCenterDatabase/v2");
    const QDir history(path + QStringLiteral("History/"));
    for (const QFileInfo& fileInfo : history.entryInfoList({QStringLiteral("*.TCX")}, QDir::Files)) {
        const XmlNodePtr root = XmlNode::parseFile(fileInfo.absoluteFilePath());
        // "//ns:Activity/ns:Id"
        for (const XmlNode* activity : root->descendants(tcxNs, QStringLiteral("Activity"))) {
            for (const XmlNode* id : activity->childElements(tcxNs, QStringLiteral("Id")))
                historyItems_.push_back(std::make_shared<HistoryItem>(displayName_, id->innerText(), QDir::toNativeSeparators(fileInfo.absoluteFilePath())));
        }
    }
}

}  // namespace fr::importers
