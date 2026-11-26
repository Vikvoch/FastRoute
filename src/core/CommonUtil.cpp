#include "core/CommonUtil.h"

#include "core/Foundation.h"

#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRandomGenerator>
#include <QStandardPaths>
#include <QUrl>

namespace fr {

namespace {
QString tempFileNameHelper(const QString& fileName, const QString& extension) {
    if (extension.isNull()) return QFileInfo(fileName).fileName();
    return QFileInfo(fileName).completeBaseName() + "." + extension;
}

// Path.GetFileNameWithoutExtension / Path.GetExtension (last extension only).
QString fileNameWithoutExtension(const QString& fileName) {
    const QString name = QFileInfo(fileName).fileName();
    const int dot = static_cast<int>(name.lastIndexOf('.'));
    return dot < 0 ? name : name.left(dot);
}

QString extensionOf(const QString& fileName) {
    const QString name = QFileInfo(fileName).fileName();
    const int dot = static_cast<int>(name.lastIndexOf('.'));
    return dot < 0 ? QString() : name.mid(dot);
}

// FastRoute: the original concatenated GetTempPath() (no trailing separator) and the file name, which put
// temp files next to (not inside) the Temp folder. Add the separator and make sure the folder exists.
QString tempDirWithSeparator() {
    const QString path = CommonUtil::getTempPath();
    QDir().mkpath(path);
    return path + "/";
}
}  // namespace

QString CommonUtil::getApplicationDataPath() { return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation); }

QString CommonUtil::getTempFileName(const QString& extension) {
    const QString ext = extension.isNull() ? QStringLiteral("tmp") : extension;
    const QString tempPath = tempDirWithSeparator();
    QString text;
    do {
        text = tempPath + QString::number(DateTime::now().ticks()) + "_" +
               QString::number(QRandomGenerator::global()->bounded(0, 999999)) + "." + ext;
    } while (QFile::exists(text));
    return text;
}

QString CommonUtil::getTempFileName(const QString& suggestedFileName, const QString& extension) {
    const QString tempPath = tempDirWithSeparator();
    QString text = tempPath + createValidFileName(tempFileNameHelper(suggestedFileName, extension));
    int n = 0;
    while (QFile::exists(text)) {
        n++;
        const QString fileName = fileNameWithoutExtension(suggestedFileName) + QString(" (%1)").arg(n) + extensionOf(suggestedFileName);
        text = tempPath + createValidFileName(tempFileNameHelper(fileName, extension));
    }
    return text;
}

QString CommonUtil::getTempPath() { return QDir(getApplicationDataPath()).filePath("Temp"); }

void CommonUtil::clearTempFolder() {
    QDir dir(getTempPath());
    if (!dir.exists()) return;
    for (const QFileInfo& fi : dir.entryInfoList(QDir::Files | QDir::Hidden | QDir::System)) QFile::remove(fi.absoluteFilePath());
    for (const QFileInfo& fi : dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System))
        QDir(fi.absoluteFilePath()).removeRecursively();
}

QString CommonUtil::getDownloadedFileName(const QString& fileName) {
    if (!fileName.startsWith("http")) return fileName;
    const QString tempFileName = getTempFileName(fileName, QString());
    QNetworkAccessManager manager;
    QNetworkRequest request{QUrl(fileName)};
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply* reply = manager.get(request);
    QEventLoop loop;
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    loop.exec();
    const bool ok = reply->error() == QNetworkReply::NoError;
    const QString errorString = reply->errorString();
    const QByteArray data = ok ? reply->readAll() : QByteArray();
    reply->deleteLater();
    if (!ok) throw Exception(errorString);
    QFile file(tempFileName);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size()) throw Exception(file.errorString());
    return tempFileName;
}

QString CommonUtil::createValidFileName(const QString& fileName) {
    // Path.GetInvalidFileNameChars() / GetInvalidPathChars() on Windows.
    QString text = fileName.trimmed();
    QString result;
    result.reserve(text.size());
    for (const QChar c : text) {
        const ushort u = c.unicode();
        if (u < 32 || c == '"' || c == '<' || c == '>' || c == '|' || c == ':' || c == '*' || c == '?' || c == '\\' || c == '/')
            continue;
        result.append(c);
    }
    return result;
}

void CommonUtil::copyStream(QIODevice& input, QIODevice& output) {
    char buffer[8192];
    qint64 count;
    while ((count = input.read(buffer, sizeof(buffer))) > 0) output.write(buffer, count);
}

}  // namespace fr
