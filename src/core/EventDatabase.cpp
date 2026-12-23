#include "core/EventDatabase.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStringList>

#include <algorithm>

namespace fr::database {

namespace {

constexpr int kFormatVersion = 1;

QString tr(const char* s) { return QCoreApplication::translate("EventDatabase", s); }

QString dateText(const QDate& date) { return date.toString(QStringLiteral("yyyy_MM_dd")); }

struct DayFolder {
    QString name;
    int number = 0;  // 0: not numbered
    QString rest;    // " level place"
};

std::vector<DayFolder> foldersOfDay(const QString& databaseFolder, const QDate& date) {
    std::vector<DayFolder> result;
    if (databaseFolder.isEmpty() || !date.isValid()) return result;
    const QRegularExpression re(QStringLiteral("^%1(?:-(\\d+))?((?: .*)?)$").arg(dateText(date)));
    for (const QString& name : QDir(databaseFolder).entryList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden, QDir::Name)) {
        const auto m = re.match(name);
        if (m.hasMatch()) result.push_back({name, m.captured(1).toInt(), m.captured(2)});
    }
    return result;
}

QString jsonFileName(const QString& folder) { return QDir(folder).filePath(QLatin1String(kEventFileName)); }

QJsonObject readJson(const QString& folder) {
    QFile file(jsonFileName(folder));
    const bool opened = file.open(QIODevice::ReadOnly);
    const QJsonDocument doc = opened ? QJsonDocument::fromJson(file.readAll()) : QJsonDocument();
    if (!doc.isObject()) throw Exception(tr("Could not read the file \"%1\".").arg(QLatin1String(kEventFileName)));
    return doc.object();
}

void writeJson(const QString& folder, const QJsonObject& o) {
    QSaveFile file(jsonFileName(folder));
    const QByteArray json = QJsonDocument(o).toJson();
    if (!file.open(QIODevice::WriteOnly) || file.write(json) != json.size() || !file.commit())
        throw Exception(tr("Could not write the file \"%1\".").arg(QLatin1String(kEventFileName)));
}

// The route keeps its name unless the map, the document or event.json has it.
QString routeFileName(const QString& routeSource, const EventInfo& info) {
    const QString name = QFileInfo(routeSource).fileName();
    const QStringList taken{info.mapFile, mapBaseName(info) + QStringLiteral(".qrt"), QLatin1String(kEventFileName)};
    if (!taken.contains(name, Qt::CaseInsensitive)) return name;
    const qsizetype dot = name.indexOf(QLatin1Char('.'), QFileInfo(name).completeBaseName().size());
    return name.left(dot) + QStringLiteral(" route") + name.mid(dot);
}

}  // namespace

QJsonObject EventInfo::toJson() const {
    QJsonObject o;
    o["formatVersion"] = kFormatVersion;
    o["date"] = date.toString(Qt::ISODate);
    o["startTime"] = startTime.isValid() ? QJsonValue(startTime.toOffsetFromUtc(startTime.offsetFromUtc()).toString(Qt::ISODate)) : QJsonValue();
    o["startPosition"] = startPosition ? QJsonValue(QJsonObject{{"lat", startPosition->latitude()}, {"lon", startPosition->longitude()}})
                                       : QJsonValue();
    o["name"] = name;
    o["location"] = location;
    o["level"] = level;
    o["discipline"] = discipline;
    o["organiser"] = organiser;
    o["region"] = region;
    o["mapName"] = mapName;
    o["category"] = category;
    o["mapFile"] = mapFile;
    o["routeFile"] = routeFile;
    o["orisId"] = orisId.isEmpty() ? QJsonValue() : QJsonValue(orisId);
    return o;
}

EventInfo EventInfo::fromJson(const QJsonObject& o) {
    EventInfo e;
    e.date = QDate::fromString(o.value("date").toString(), Qt::ISODate);
    e.startTime = QDateTime::fromString(o.value("startTime").toString(), Qt::ISODate);
    if (o.value("startPosition").isObject()) {
        const QJsonObject p = o.value("startPosition").toObject();
        e.startPosition = LongLat(p.value("lon").toDouble(), p.value("lat").toDouble());
    }
    e.name = o.value("name").toString();
    e.location = o.value("location").toString();
    e.level = o.value("level").toString();
    e.discipline = o.value("discipline").toString();
    e.organiser = o.value("organiser").toString();
    e.region = o.value("region").toString();
    e.mapName = o.value("mapName").toString();
    e.category = o.value("category").toString();
    e.mapFile = o.value("mapFile").toString();
    e.routeFile = o.value("routeFile").toString();
    e.orisId = o.value("orisId").toVariant().toString();  // a number if typed by hand
    return e;
}

bool isEventFolder(const QString& folder) { return !folder.isEmpty() && QFileInfo(jsonFileName(folder)).isFile(); }

EventInfo readEvent(const QString& folder) { return EventInfo::fromJson(readJson(folder)); }

void saveEvent(const QString& folder, const EventInfo& info) {
    QJsonObject o = readJson(folder);
    const QJsonObject before = EventInfo::fromJson(o).toJson();
    const QJsonObject after = info.toJson();
    for (auto it = after.begin(); it != after.end(); ++it)
        if (before.value(it.key()) != it.value()) o[it.key()] = it.value();
    writeJson(folder, o);
}

void writeEvent(const QString& folder, const EventInfo& info) { writeJson(folder, info.toJson()); }

QString sanitizeFileName(const QString& name) {
    static const QRegularExpression forbidden(QStringLiteral("[<>:\"/\\\\|?*\\x00-\\x1f]"));
    QString s = name;
    s.replace(forbidden, QStringLiteral("-"));
    s = s.simplified();
    while (s.endsWith(QLatin1Char('.')) || s.endsWith(QLatin1Char(' '))) s.chop(1);
    return s;
}

QString mapBaseName(const EventInfo& info) { return sanitizeFileName(info.mapName + QLatin1Char(' ') + info.category); }

FolderPlan planFolder(const QString& databaseFolder, const EventInfo& info) {
    FolderPlan plan;
    const std::vector<DayFolder> existing = foldersOfDay(databaseFolder, info.date);
    int number = 0;
    if (existing.size() == 1 && existing[0].number == 0) {
        plan.renameFrom = existing[0].name;
        plan.renameTo = dateText(info.date) + QStringLiteral("-1") + existing[0].rest;
        number = 2;
    } else if (!existing.empty()) {
        int highest = static_cast<int>(existing.size());
        for (const DayFolder& f : existing) highest = std::max(highest, f.number);
        number = highest + 1;
    }
    // The level ends at the first space after the date, so it cannot contain one itself.
    const QString level = info.level.simplified().replace(QLatin1Char(' '), QLatin1Char('_'));
    plan.folderName = sanitizeFileName(dateText(info.date) + (number > 0 ? QStringLiteral("-%1").arg(number) : QString()) + QLatin1Char(' ') +
                                       level + QLatin1Char(' ') + info.location);
    return plan;
}

QString findOrisEvent(const QString& databaseFolder, const QDate& date, const QString& orisId) {
    if (orisId.isEmpty()) return QString();
    for (const DayFolder& f : foldersOfDay(databaseFolder, date)) {
        QFile file(QDir(databaseFolder).filePath(f.name + QLatin1Char('/') + QLatin1String(kEventFileName)));
        if (!file.open(QIODevice::ReadOnly)) continue;
        if (EventInfo::fromJson(QJsonDocument::fromJson(file.readAll()).object()).orisId == orisId) return f.name;
    }
    return QString();
}

CreatedEvent createEvent(const QString& databaseFolder, const EventInfo& infoIn, const QString& mapSource, const QString& routeSource) {
    const QDir database(databaseFolder);
    if (databaseFolder.isEmpty() || !database.exists()) throw Exception(tr("The database folder does not exist."));

    EventInfo info = infoIn;
    const QString baseName = mapBaseName(info);
    const QString suffix = QFileInfo(mapSource).suffix();
    info.mapFile = suffix.isEmpty() ? baseName : baseName + QLatin1Char('.') + suffix;
    info.routeFile = routeFileName(routeSource, info);

    const FolderPlan plan = planFolder(databaseFolder, info);
    CreatedEvent result;
    result.folder = database.absoluteFilePath(plan.folderName);
    const QDir folder(result.folder);
    result.mapFile = folder.filePath(info.mapFile);
    result.routeFile = folder.filePath(info.routeFile);
    result.documentFile = folder.filePath(baseName + QStringLiteral(".qrt"));

    QStringList createdFiles;
    bool folderCreated = false;
    try {
        if (!plan.renameFrom.isEmpty()) {
            const QString from = database.absoluteFilePath(plan.renameFrom);
            const QString to = database.absoluteFilePath(plan.renameTo);
            if (QFileInfo::exists(to) || !QDir().rename(from, to))
                throw Exception(tr("Could not rename the folder \"%1\". Close the files in it and try again.").arg(plan.renameFrom));
            result.renamedFrom = from;
            result.renamedTo = to;
        }
        // The dropped files may be in the folder that was just renamed.
        const auto currentPath = [&result](const QString& f) {
            const QString path = QDir::fromNativeSeparators(QFileInfo(f).absoluteFilePath());
            const bool moved = !result.renamedFrom.isEmpty() && path.startsWith(result.renamedFrom + QLatin1Char('/'), Qt::CaseInsensitive);
            return moved ? result.renamedTo + path.mid(result.renamedFrom.size()) : path;
        };
        if (QFileInfo::exists(result.folder) || !database.mkdir(plan.folderName))
            throw Exception(tr("Could not create the folder \"%1\".").arg(plan.folderName));
        folderCreated = true;
        const auto copy = [&createdFiles](const QString& from, const QString& to) {
            // QFile::copy does not overwrite.
            if (!QFile::copy(from, to)) throw Exception(tr("Could not copy the file \"%1\".").arg(QFileInfo(from).fileName()));
            createdFiles << to;
        };
        copy(currentPath(mapSource), result.mapFile);
        copy(currentPath(routeSource), result.routeFile);

        const QString jsonFile = folder.filePath(QLatin1String(kEventFileName));
        QFile file(jsonFile);
        const QByteArray json = QJsonDocument(info.toJson()).toJson();
        const bool opened = file.open(QIODevice::WriteOnly | QIODevice::NewOnly);
        if (opened) createdFiles << jsonFile;
        if (!opened || file.write(json) != json.size() || !file.flush())
            throw Exception(tr("Could not write the file \"%1\".").arg(QLatin1String(kEventFileName)));
    } catch (const Exception&) {
        for (const QString& f : createdFiles) {
            QFile::setPermissions(f, QFile::permissions(f) | QFileDevice::WriteUser);
            QFile::remove(f);
        }
        if (folderCreated) database.rmdir(plan.folderName);
        if (!result.renamedTo.isEmpty()) QDir().rename(result.renamedTo, result.renamedFrom);
        throw;
    }
    return result;
}

}  // namespace fr::database
