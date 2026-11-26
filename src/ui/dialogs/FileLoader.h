// Port of QuickRoute.UI.Forms.FileLoader (+ SourceType, ImageFileFormat, LoadedEventArgs, ErrorEventArgs):
// loads a file from disk or downloads it from a url (asynchronously).
#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>

class QNetworkAccessManager;
class QNetworkReply;

namespace fr::ui {

enum class SourceType : int { Disk = 0, Url, Unknown };

enum class ImageFileFormat : int { ImageFile = 0, QuickRouteFile, KmzFile };

struct LoadedEventArgs {
    QByteArray data;
    SourceType sourceType = SourceType::Unknown;
};

struct ErrorEventArgs {
    QString exceptionMessage;  // C# Exception -> its message
    SourceType sourceType = SourceType::Unknown;
};

// C# DownloadProgressChangedEventArgs
struct DownloadProgressChangedEventArgs {
    qint64 bytesReceived = 0;
    qint64 totalBytesToReceive = -1;
    int progressPercentage = 0;
};

class FileLoader : public QObject {
    Q_OBJECT

public:
    explicit FileLoader(const QString& fileNameOrUrl, QObject* parent = nullptr);
    ~FileLoader() override;

    // Emits loaded() synchronously for disk files; asynchronously for urls. Emits error() otherwise.
    void load();
    // C# Dispose(): cancels a running download.
    void dispose();

    static bool isWellFormedAbsoluteUrl(const QString& s);

signals:
    void loaded(const fr::ui::LoadedEventArgs& e);
    void progressChanged(const fr::ui::DownloadProgressChangedEventArgs& e);
    void error(const fr::ui::ErrorEventArgs& e);

private:
    void loadFromDisk(const QString& fileName);
    void loadFromUrl(const QString& url);

    QString fileNameOrUrl_;
    QNetworkAccessManager* network_ = nullptr;
    QNetworkReply* reply_ = nullptr;
};

}  // namespace fr::ui
