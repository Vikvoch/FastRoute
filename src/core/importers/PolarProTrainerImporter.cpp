#include "core/importers/PolarProTrainerImporter.h"

#include "core/importers/GPXImporter.h"
#include "core/importers/ImportResult.h"
#include "core/importers/PersonSessionSelector.h"
#include "core/importers/PolarSession.h"
#include "core/importers/RouteImporterUtil.h"
#include "core/importers/XmlNode.h"

#include <algorithm>

namespace fr::importers {

bool PolarProTrainerImporter::isConnected() const {
    for (const QString& path : paths_)
        if (QDir(path).exists()) return true;
    return false;
}

std::vector<PolarPersonPtr> PolarProTrainerImporter::getPersons(const QFileInfoList& personDirectories) {
    std::vector<PolarPersonPtr> list;
    for (const QFileInfo& personDirectory : personDirectories) {
        auto polarPerson = std::make_shared<PolarPerson>(personDirectory.fileName(), std::vector<PolarSessionPtr>());
        const QFileInfoList subDirectories = QDir(personDirectory.absoluteFilePath()).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QFileInfo& item : subDirectories) {
            bool isNumber = false;
            item.fileName().toInt(&isNumber);
            if (!isNumber) continue;
            const QFileInfoList files = QDir(item.absoluteFilePath()).entryInfoList({QStringLiteral("*.gpx")}, QDir::Files);
            for (const QFileInfo& fileInfo : files) {
                if (auto polarSession = createPersonSessionFromFile(fileInfo.absoluteFilePath())) polarPerson->sessions().push_back(polarSession);
            }
        }
        // Sort() then Reverse(): newest first.
        auto& sessions = polarPerson->sessions();
        std::stable_sort(sessions.begin(), sessions.end(), [](const PolarSessionPtr& a, const PolarSessionPtr& b) { return a->compareTo(*b) < 0; });
        std::reverse(sessions.begin(), sessions.end());
        list.push_back(polarPerson);
    }
    return list;
}

PolarSessionPtr PolarProTrainerImporter::createPersonSessionFromFile(const QString& fileName) {
    PolarSessionPtr result;
    try {
        const XmlNodePtr root = XmlNode::parseFile(fileName);
        if (root->localName != QLatin1String("gpx")) return nullptr;
        for (const QString ns : {QStringLiteral("http://www.topografix.com/GPX/1/0"), QStringLiteral("http://www.topografix.com/GPX/1/1")}) {
            if (root->namespaceUri != ns) continue;
            if (const XmlNode* time = root->child(ns, QStringLiteral("time"))) {
                // XPathNavigator.ValueAsDateTime
                if (const auto dt = RouteImporterUtil::parseXmlDateTime(time->innerText().trimmed()))
                    result = std::make_shared<PolarSession>(*dt, fileName);
            }
        }
    } catch (...) {
    }
    return result;
}

std::vector<PolarPersonPtr> PolarProTrainerImporter::getPersons() const {
    std::vector<PolarPersonPtr> list;
    for (const QString& path : paths_) {
        const QDir directory(path);
        if (!directory.exists()) continue;
        QFileInfoList directories = directory.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
        directories.removeIf([](const QFileInfo& di) {
            const QString name = di.fileName().toLower();
            return name == QLatin1String("logo") || name == QLatin1String("samples") || name == QLatin1String("themes") || name == QLatin1String("usb");
        });
        const auto persons = getPersons(directories);
        list.insert(list.end(), persons.begin(), persons.end());
    }
    return list;
}

QDialog::DialogCode PolarProTrainerImporter::showPreImportDialogs() {
    raiseBeginWork();
    const std::vector<PolarPersonPtr> list = getPersons();
    raiseEndWork();
    PersonSessionSelector personSessionSelector(list);
    const auto dialogResult = static_cast<QDialog::DialogCode>(personSessionSelector.exec());
    if (dialogResult == QDialog::Accepted) sessionToImport_ = personSessionSelector.selectedSession();
    return dialogResult;
}

void PolarProTrainerImporter::import() {
    importResult_ = std::make_shared<ImportResult>();
    if (!sessionToImport_) throw Exception(QStringLiteral("No Polar ProTrainer session selected."));
    GPXImporter gpxImporter;
    gpxImporter.setFileName(sessionToImport_->fileName());
    gpxImporter.import();
    importResult_ = gpxImporter.importResult();
}

}  // namespace fr::importers
