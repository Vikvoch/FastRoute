// Port of QuickRoute.BusinessEntities.FileFormatManager.
#pragma once

#include <QString>

#include <vector>

namespace fr {

class FileFormatManager {
public:
    FileFormatManager() = delete;

    static std::vector<QString> getQuickRouteFileExtensions() { return {".qrt", ".jpg", ".jpeg"}; }
};

}  // namespace fr
