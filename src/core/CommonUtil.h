// Port of QuickRoute.Common.CommonUtil.
#pragma once

#include <QString>

class QIODevice;

namespace fr {

class CommonUtil {
public:
    CommonUtil() = delete;

    // FastRoute: QStandardPaths::AppDataLocation (the original used %APPDATA%\QuickRoute).
    static QString getApplicationDataPath();

    // A unique, non-existing file name in the temp folder; a null extension means "tmp".
    static QString getTempFileName(const QString& extension = QString());
    // Temp file name based on suggestedFileName (" (n)" appended until unique); a null extension keeps the
    // suggested file's extension.
    static QString getTempFileName(const QString& suggestedFileName, const QString& extension);

    // <application data path>/Temp
    static QString getTempPath();
    static void clearTempFolder();

    // If fileName starts with "http", downloads it (synchronously) to a temp file and returns that file's name;
    // otherwise returns fileName unchanged. Throws fr::Exception on download failure.
    static QString getDownloadedFileName(const QString& fileName);

    // Removes characters that are invalid in Windows file names / paths.
    static QString createValidFileName(const QString& fileName);

    static void copyStream(QIODevice& input, QIODevice& output);
};

}  // namespace fr
