#include "ui/widgets/DragDropManager.h"

#include <QDir>
#include <QFileInfo>
#include <QMimeData>
#include <QUrl>

namespace fr::ui {

std::vector<QString> DragDropManager::getDroppedFileNames(const QMimeData* data,
                                                          const std::optional<std::vector<QString>>& allowedFileExtensions) const {
    std::vector<QString> list;
    if (!data) return list;
    if (data->hasUrls()) {
        std::vector<QString> files;
        for (const QUrl& url : data->urls()) {
            if (url.isLocalFile()) files.push_back(QDir::toNativeSeparators(url.toLocalFile()));
        }
        list = filterFileNamesByExtension(files, allowedFileExtensions);
        // FastRoute: web urls dropped from a browser arrive as urls (DataFormats.StringFormat in WinForms).
        if (list.empty()) {
            for (const QUrl& url : data->urls()) {
                if (!url.isLocalFile() && url.scheme().startsWith("http")) {
                    list.push_back(url.toString());
                    break;
                }
            }
        }
    }
    if (list.empty() && data->hasText()) {
        const QString text = data->text();
        if (text.startsWith("http") || QFileInfo::exists(text)) list.push_back(text);
    }
    return list;
}

std::vector<QString> DragDropManager::filterFileNamesByExtension(const std::vector<QString>& fileNames,
                                                                 const std::optional<std::vector<QString>>& allowedFileExtensions) {
    if (!allowedFileExtensions) return fileNames;
    std::vector<QString> list;
    for (const QString& fileName : fileNames) {
        for (const QString& ext : *allowedFileExtensions) {
            if (fileName.endsWith(ext, Qt::CaseInsensitive)) {
                list.push_back(fileName);
                break;
            }
        }
    }
    return list;
}

}  // namespace fr::ui
