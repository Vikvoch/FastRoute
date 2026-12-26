#include "core/EventDatabase.h"

#include "core/OrisEvents.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStringList>
#include <QUuid>

#include <algorithm>

namespace fr::database {

namespace {

constexpr int kFormatVersion = 2;
constexpr int kMapsFormatVersion = 3;  // only files with several maps, so that others stay as they were

QString tr(const char* s) { return QCoreApplication::translate("EventDatabase", s); }

QString newUuid() { return QUuid::createUuid().toString(QUuid::WithoutBraces); }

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
    QStringList taken{info.mapFile, mapBaseName(info) + QStringLiteral(".qrt"), QLatin1String(kEventFileName)};
    for (const EventMap& m : info.maps) taken << m.document << m.mapFile;
    if (!taken.contains(name, Qt::CaseInsensitive)) return name;
    const qsizetype dot = name.indexOf(QLatin1Char('.'), QFileInfo(name).completeBaseName().size());
    return name.left(dot) + QStringLiteral(" route") + name.mid(dot);
}

}  // namespace

namespace {

QJsonArray mapsToJson(const std::vector<EventMap>& maps) {
    QJsonArray a;
    for (const EventMap& m : maps)
        a.append(QJsonObject{{"document", m.document}, {"mapFile", m.mapFile}});
    return a;
}

bool sameFile(const QString& a, const QString& b) { return a.compare(b, Qt::CaseInsensitive) == 0; }

}  // namespace

QJsonObject EventInfo::toJson() const {
    QJsonObject o;
    o["formatVersion"] = maps.empty() ? kFormatVersion : kMapsFormatVersion;
    if (!maps.empty()) o["maps"] = mapsToJson(maps);
    o["uuid"] = uuid;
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
    o["parentOrisId"] = parentOrisId.isEmpty() ? QJsonValue() : QJsonValue(parentOrisId);
    o["type"] = training ? QStringLiteral("training") : QStringLiteral("race");
    o["sport"] = sport;
    o["night"] = night;
    o["course"] = course.toJson();
    o["result"] = result.toJson();
    o["mapScale"] = mapScale ? QJsonValue(*mapScale) : QJsonValue();
    o["contourInterval"] = contourInterval ? QJsonValue(*contourInterval) : QJsonValue();
    o["resultsUrl"] = resultsUrl.isEmpty() ? QJsonValue() : QJsonValue(resultsUrl);
    return o;
}

EventInfo EventInfo::fromJson(const QJsonObject& o) {
    EventInfo e;
    e.uuid = o.value("uuid").toString();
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
    e.parentOrisId = o.value("parentOrisId").toVariant().toString();
    // Files of version 1 have neither.
    e.training = o.contains("type") ? o.value("type").toString() == QLatin1String("training") : oris::isTraining(e.level, e.discipline);
    e.sport = o.value("sport").toString(e.sport);
    e.night = o.value("night").toBool(oris::isNight(e.discipline));
    e.course = Course::fromJson(o.value("course"));
    e.result = Result::fromJson(o.value("result"));
    if (const int scale = o.value("mapScale").toInt(); scale > 0) e.mapScale = scale;
    if (const double interval = o.value("contourInterval").toDouble(); interval > 0.0) e.contourInterval = interval;
    e.resultsUrl = o.value("resultsUrl").toString();
    for (const QJsonValue& v : o.value("maps").toArray()) {
        const QJsonObject m = v.toObject();
        // Only names: the files are always in the event's folder.
        const EventMap map{QFileInfo(m.value("document").toString()).fileName(), QFileInfo(m.value("mapFile").toString()).fileName()};
        if (!map.document.isEmpty()) e.maps.push_back(map);
    }
    return e;
}

bool isEventFolder(const QString& folder) { return !folder.isEmpty() && QFileInfo(jsonFileName(folder)).isFile(); }

EventInfo readEvent(const QString& folder) { return EventInfo::fromJson(readJson(folder)); }

void saveEvent(const QString& folder, const EventInfo& info) {
    QJsonObject o = readJson(folder);
    const QJsonObject before = EventInfo::fromJson(o).toJson();
    const QJsonObject after = info.toJson();
    for (auto it = after.begin(); it != after.end(); ++it)
        if (!o.contains(it.key()) || before.value(it.key()) != it.value()) o[it.key()] = it.value();
    if (info.maps.empty()) o.remove("maps");
    if (const int version = after.value("formatVersion").toInt(); o.value("formatVersion").toInt() < version) o["formatVersion"] = version;
    writeJson(folder, o);
}

QString ensureUuid(const QString& folder) {
    EventInfo info = readEvent(folder);
    if (QUuid(info.uuid).isNull()) {
        info.uuid = newUuid();
        saveEvent(folder, info);
    }
    return info.uuid;
}

void writeEvent(const QString& folder, const EventInfo& infoIn) {
    EventInfo info = infoIn;
    if (info.uuid.isEmpty()) info.uuid = newUuid();
    writeJson(folder, info.toJson());
}

QString sanitizeFileName(const QString& name) {
    static const QRegularExpression forbidden(QStringLiteral("[<>:\"/\\\\|?*\\x00-\\x1f]"));
    QString s = name;
    s.replace(forbidden, QStringLiteral("-"));
    s = s.simplified();
    while (s.endsWith(QLatin1Char('.')) || s.endsWith(QLatin1Char(' '))) s.chop(1);
    return s;
}

QString mapBaseName(const EventInfo& info) { return sanitizeFileName(info.mapName + QLatin1Char(' ') + info.category); }

QStringList otherDocuments(const QString& folder, const QString& document) {
    QStringList names = QDir(folder).entryList({QStringLiteral("*.qrt")}, QDir::Files, QDir::Name);
    names.removeIf([&](const QString& n) { return sameFile(n, document); });
    return names;
}

QString firstDocument(const QString& folder) {
    const EventInfo info = readEvent(folder);
    if (!info.maps.empty()) return info.maps[0].document;
    const QString name = QFileInfo(info.mapFile).completeBaseName() + QStringLiteral(".qrt");
    return QFileInfo(QDir(folder).filePath(name)).isFile() ? name : QString();
}

bool isEventDocument(const QString& folder, const QString& document) {
    const EventInfo info = readEvent(folder);
    if (info.maps.empty()) return otherDocuments(folder, document).isEmpty() || sameFile(firstDocument(folder), document);
    return std::any_of(info.maps.begin(), info.maps.end(), [&](const EventMap& m) { return sameFile(m.document, document); });
}

EventMap addMap(const QString& folder, const QString& first, const QString& source) {
    EventInfo info = readEvent(folder);
    if (info.maps.empty()) info.maps.push_back({first, info.mapFile});
    if (info.maps.size() >= static_cast<size_t>(kMaxMaps)) throw Exception(tr("An event can have at most %1 maps.").arg(kMaxMaps));

    const QDir dir(folder);
    const QFileInfo file(source);
    const bool isDocument = file.suffix().compare(QLatin1String("qrt"), Qt::CaseInsensitive) == 0;
    const bool inFolder = sameFile(QFileInfo(file.absolutePath()).canonicalFilePath(), QFileInfo(folder).canonicalFilePath());
    for (const EventMap& m : info.maps)
        if (inFolder && sameFile(isDocument ? m.document : m.mapFile, file.fileName())) throw Exception(tr("The map is already part of the event."));

    // "map name category 2", or a higher number if that is taken.
    const QString suffix = file.suffix().isEmpty() ? QString() : QLatin1Char('.') + file.suffix();
    const QString base = mapBaseName(info).isEmpty() ? QStringLiteral("map") : mapBaseName(info);
    QString name;
    for (size_t n = info.maps.size() + 1; name.isEmpty(); n++) {
        const QString candidate = base + QLatin1Char(' ') + QString::number(n);
        const bool linked = std::any_of(info.maps.begin(), info.maps.end(), [&](const EventMap& m) { return sameFile(m.document, candidate + QStringLiteral(".qrt")); });
        if (!linked && !QFileInfo::exists(dir.filePath(candidate + suffix)) && !QFileInfo::exists(dir.filePath(candidate + QStringLiteral(".qrt")))) name = candidate;
    }
    const QString target = inFolder ? file.fileName() : name + suffix;
    const EventMap map{isDocument ? target : name + QStringLiteral(".qrt"), isDocument ? QString() : target};
    if (!inFolder && !QFile::copy(source, dir.filePath(target))) throw Exception(tr("Could not copy the file \"%1\".").arg(file.fileName()));
    info.maps.push_back(map);
    try {
        saveEvent(folder, info);
    } catch (const Exception&) {
        if (!inFolder) QFile::remove(dir.filePath(target));
        throw;
    }
    return map;
}

void removeMap(const QString& folder, int index) {
    EventInfo info = readEvent(folder);
    if (index < 1 || index >= static_cast<int>(info.maps.size())) return;
    info.maps.erase(info.maps.begin() + index);
    if (info.maps.size() == 1) info.maps.clear();
    saveEvent(folder, info);
}

void replaceMapFile(const QString& folder, const QString& document, const QString& source) {
    EventInfo info = readEvent(folder);
    const QDir dir(folder);
    const QFileInfo file(source);
    const auto failed = [&file] { return Exception(tr("Could not copy the file \"%1\".").arg(file.fileName())); };
    const auto map = std::find_if(info.maps.begin(), info.maps.end(), [&](const EventMap& m) { return sameFile(m.document, document); });
    const bool first = map == info.maps.begin();  // also without a list of maps
    const QString old = map != info.maps.end() ? map->mapFile : info.mapFile;
    // The document of an event with one map is found by the name of the image, so that stays.
    const QString base = QFileInfo(old.isEmpty() ? document : old).completeBaseName();
    const QString suffix = file.suffix().isEmpty() ? QString() : QLatin1Char('.') + file.suffix();
    if (!file.isFile() || sameFile(suffix, QStringLiteral(".qrt"))) throw failed();

    const QString target = dir.filePath(base + suffix);
    QString kept;
    bool copied = false;
    try {
        if (file.canonicalFilePath() != QFileInfo(target).canonicalFilePath()) {
            if (QFileInfo::exists(target)) {
                QString name = dir.filePath(base + QStringLiteral(" old") + suffix);
                for (int n = 2; QFileInfo::exists(name); n++) name = dir.filePath(base + QStringLiteral(" old %1").arg(n) + suffix);
                if (!QFile::rename(target, name)) throw failed();
                kept = name;
            }
            if (!QFile::copy(source, target)) throw failed();
            copied = true;
        }
        if (map != info.maps.end()) map->mapFile = base + suffix;
        if (first) info.mapFile = base + suffix;
        saveEvent(folder, info);
    } catch (const Exception&) {
        if (copied) QFile::remove(target);
        if (!kept.isEmpty()) QFile::rename(kept, target);
        throw;
    }
}

void replaceRouteFile(const QString& folder, const QString& source, const QDateTime& startTime, const std::optional<LongLat>& startPosition) {
    EventInfo info = readEvent(folder);
    const QDir dir(folder);
    const QString wanted = routeFileName(source, info);
    const auto isSource = [&](const QString& name) { return QFileInfo(dir.filePath(name)).canonicalFilePath() == QFileInfo(source).canonicalFilePath(); };
    QString name = wanted;
    const qsizetype dot = wanted.indexOf(QLatin1Char('.'), QFileInfo(wanted).completeBaseName().size());
    for (int n = 2; QFileInfo::exists(dir.filePath(name)) && !isSource(name); n++)
        name = dot < 0 ? wanted + QStringLiteral(" %1").arg(n) : wanted.left(dot) + QStringLiteral(" %1").arg(n) + wanted.mid(dot);
    const bool copy = !QFileInfo::exists(dir.filePath(name));
    if (copy && !QFile::copy(source, dir.filePath(name))) throw Exception(tr("Could not copy the file \"%1\".").arg(QFileInfo(source).fileName()));
    info.routeFile = name;
    info.startTime = startTime;
    info.startPosition = startPosition;
    try {
        saveEvent(folder, info);
    } catch (const Exception&) {
        if (copy) QFile::remove(dir.filePath(name));
        throw;
    }
}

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

CreatedEvent createEvent(const QString& databaseFolder, const EventInfo& infoIn, const QString& mapSource, const QString& routeSource, const QStringList& moreMaps) {
    const QDir database(databaseFolder);
    if (databaseFolder.isEmpty() || !database.exists()) throw Exception(tr("The database folder does not exist."));

    EventInfo info = infoIn;
    info.uuid = newUuid();
    const QString baseName = mapBaseName(info);
    const QString suffix = QFileInfo(mapSource).suffix();
    info.mapFile = suffix.isEmpty() ? baseName : baseName + QLatin1Char('.') + suffix;
    if (moreMaps.size() >= kMaxMaps) throw Exception(tr("An event can have at most %1 maps.").arg(kMaxMaps));
    if (!moreMaps.isEmpty()) info.maps.push_back({baseName + QStringLiteral(".qrt"), info.mapFile});
    for (const QString& source : moreMaps) {
        const QString name = baseName + QLatin1Char(' ') + QString::number(info.maps.size() + 1), extra = QFileInfo(source).suffix();
        info.maps.push_back({name + QStringLiteral(".qrt"), extra.isEmpty() ? name : name + QLatin1Char('.') + extra});
    }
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
        for (qsizetype i = 0; i < moreMaps.size(); i++) copy(currentPath(moreMaps[i]), folder.filePath(info.maps[static_cast<size_t>(i) + 1].mapFile));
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
