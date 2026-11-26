#include "core/importers/GarminANTAgentImporter.h"

#include "core/importers/ANTDevice.h"
#include "core/importers/HistoryItem.h"
#include "core/importers/ImportResult.h"
#include "core/importers/SessionSelector.h"
#include "core/importers/TCXImporter.h"

#include <QDir>

namespace fr::importers {

bool GarminANTAgentImporter::isConnected() const { return !path_.isEmpty() && QDir(path_).exists(); }

std::vector<HistoryItemPtr> GarminANTAgentImporter::getHistoryItems() const {
    std::vector<HistoryItemPtr> list;
    const QDir directory(path_);
    for (const QFileInfo& deviceDirectory : directory.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const ANTDevice antDevice(deviceDirectory.absoluteFilePath() + QStringLiteral("/"));
        for (const auto& historyItem : antDevice.historyItems()) list.insert(list.begin(), historyItem);
    }
    return list;
}

QDialog::DialogCode GarminANTAgentImporter::showPreImportDialogs() {
    const std::vector<HistoryItemPtr> list = getHistoryItems();
    SessionSelector sessionSelector;
    raiseBeginWork();
    QStringList texts;
    for (const auto& item : list) texts.append(item->toString());
    sessionSelector.setSessions(texts);
    raiseEndWork();
    const auto dialogResult = static_cast<QDialog::DialogCode>(sessionSelector.exec());
    if (dialogResult == QDialog::Accepted) {
        const int index = sessionSelector.selectedIndex();
        if (index >= 0 && index < static_cast<int>(list.size())) itemToImport_ = list[static_cast<size_t>(index)];
    }
    return dialogResult;
}

void GarminANTAgentImporter::import() {
    importResult_ = std::make_shared<ImportResult>();
    if (!itemToImport_) throw Exception(QStringLiteral("No Garmin ANT Agent activity selected."));
    TCXImporter tcxImporter;
    tcxImporter.setFileName(itemToImport_->fileName());
    const auto id = RouteImporterUtil::parseDateTime(itemToImport_->id());
    if (!id) throw Exception(QStringLiteral("The string '%1' is not a valid DateTime.").arg(itemToImport_->id()));
    tcxImporter.setIdToImport(RouteImporterUtil::formatSortableDateTime(*id));
    tcxImporter.import();
    importResult_ = tcxImporter.importResult();
}

}  // namespace fr::importers
