// Port of QuickRoute.Controls.DragDropManager.
#pragma once

#include <QString>

#include <optional>
#include <vector>

class QMimeData;

namespace fr::ui {

class DragDropManager {
public:
    // FastRoute: whether a drag brings files: urls, or their paths as text (e.g. from an editor's file list).
    static bool hasFiles(const QMimeData* data);
    // C# GetDroppedFileNames(DragEventArgs e, IEnumerable<string> allowedFileExtensions = null).
    // Local file drops (filtered by extension, case-insensitive), then a text drop that is a http url or an
    // existing file.
    std::vector<QString> getDroppedFileNames(const QMimeData* data,
                                             const std::optional<std::vector<QString>>& allowedFileExtensions = std::nullopt) const;

private:
    static std::vector<QString> filterFileNamesByExtension(const std::vector<QString>& fileNames,
                                                           const std::optional<std::vector<QString>>& allowedFileExtensions);
};

}  // namespace fr::ui
