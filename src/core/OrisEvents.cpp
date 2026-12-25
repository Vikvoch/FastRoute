#include "core/OrisEvents.h"

#include "core/LinearAlgebraUtil.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>

namespace fr::oris {

namespace {

const QString kSplitsUrl = QStringLiteral("https://oris.ceskyorientak.cz/Mezicasy?compid=");
constexpr double kNearbyDistance = 5000.0;
constexpr double kSameVenueDistance = 1000.0;
constexpr int kMaxSameVenueEvents = 5;
constexpr int kStartTimeMarginSeconds = 15 * 60;

// Ids and coordinates come as strings or numbers.
QString text(const QJsonObject& o, const char* key) { return o.value(QLatin1String(key)).toVariant().toString().simplified(); }

QString idText(const QJsonObject& o, const char* key) {
    const QString s = text(o, key);
    return s == QLatin1String("0") ? QString() : s;
}

std::optional<QJsonValue> replyData(const QByteArray& json) {
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isObject()) return std::nullopt;
    const QJsonObject o = doc.object();
    if (o.value(QLatin1String("Status")).toString() != QLatin1String("OK")) return std::nullopt;
    return o.value(QLatin1String("Data"));
}

std::optional<LongLat> parsePosition(const QJsonObject& o) {
    bool ok1 = false, ok2 = false;
    const double lat = text(o, "GPSLat").toDouble(&ok1);
    const double lon = text(o, "GPSLon").toDouble(&ok2);
    // "0" means not set.
    if (!ok1 || !ok2 || (lat == 0.0 && lon == 0.0) || std::abs(lat) > 90.0 || std::abs(lon) > 180.0) return std::nullopt;
    return LongLat(lon, lat);
}

// Numbers are strings; "0" means not filled in.
std::optional<double> positiveNumber(const QJsonObject& o, const char* key) {
    bool ok = false;
    const double v = text(o, key).replace(QLatin1Char(','), QLatin1Char('.')).toDouble(&ok);
    return ok && v > 0.0 ? std::optional<double>(v) : std::nullopt;
}

database::Course parseCourse(const QJsonObject& o) {
    database::Course c{positiveNumber(o, "Distance"), positiveNumber(o, "Climbing"), std::nullopt};
    if (const auto controls = positiveNumber(o, "Controls")) c.controls = qRound(*controls);
    return c;
}

Event parseEventObject(const QJsonObject& o) {
    Event e;
    e.id = idText(o, "ID");
    e.parentId = idText(o, "ParentID");
    e.name = text(o, "Name");
    e.date = QDate::fromString(text(o, "Date").left(10), Qt::ISODate);
    e.place = text(o, "Place");
    e.level = text(o.value(QLatin1String("Level")).toObject(), "ShortName");
    e.discipline = text(o.value(QLatin1String("Discipline")).toObject(), "ShortName");
    e.sport = text(o.value(QLatin1String("Sport")).toObject(), "NameCZ");
    QStringList clubs;
    for (const char* key : {"Org1", "Org2"}) {
        const QString club = text(o.value(QLatin1String(key)).toObject(), "Name");
        if (!club.isEmpty()) clubs << club;
    }
    e.organiser = clubs.join(QStringLiteral(", "));
    QStringList regions;
    const QJsonObject regionObjects = o.value(QLatin1String("Regions")).toObject();
    for (const QJsonValue& r : regionObjects) {
        const QString name = text(r.toObject(), "Name");
        if (!name.isEmpty()) regions << name;
    }
    e.region = regions.isEmpty() ? text(o, "Region") : regions.join(QStringLiteral(", "));
    const QString cancelled = text(o, "Cancelled");
    e.cancelled = !cancelled.isEmpty() && cancelled != QLatin1String("0") && cancelled != QLatin1String("false");
    e.position = parsePosition(o);
    e.map = text(o, "Map");
    e.startTime = QTime::fromString(text(o, "StartTime").left(5), QStringLiteral("H:mm"));
    const QJsonObject classes = o.value(QLatin1String("Classes")).toObject();
    for (const QJsonValue& c : classes) {
        const QString name = text(c.toObject(), "Name");
        if (name.isEmpty() || e.classes.contains(name)) continue;
        e.classes << name;
        if (const QString id = idText(c.toObject(), "ID"); !id.isEmpty()) e.classIds.insert(name, id);
        if (const database::Course course = parseCourse(c.toObject()); !course.isEmpty()) e.courses.insert(name, course);
    }
    e.classes.sort(Qt::CaseInsensitive);
    return e;
}

}  // namespace

QString eventUrl(const QString& id) {
    bool ok = false;
    const qulonglong number = id.toULongLong(&ok);
    return ok ? QStringLiteral("https://oris.ceskyorientak.cz/Zavod?id=%1").arg(number) : QString();
}

QString splitsUrl(const QString& eventId, const QString& classId) {
    bool ok1 = false, ok2 = false;
    const qulonglong event = eventId.toULongLong(&ok1), eventClass = classId.toULongLong(&ok2);
    return ok1 && ok2 ? kSplitsUrl + QStringLiteral("%1&classid=%2").arg(event).arg(eventClass) : QString();
}

bool isSplitsUrl(const QString& url) { return url.startsWith(kSplitsUrl); }

std::optional<std::vector<Event>> parseEventList(const QByteArray& json) {
    const auto data = replyData(json);
    if (!data || !(data->isObject() || data->isArray())) return std::nullopt;
    std::vector<Event> events;
    const QJsonObject o = data->toObject();
    for (const QJsonValue& v : o) {
        Event e = parseEventObject(v.toObject());
        if (!e.id.isEmpty()) events.push_back(std::move(e));
    }
    return events;
}

std::optional<Event> parseEvent(const QByteArray& json) {
    const auto data = replyData(json);
    if (!data || !data->isObject()) return std::nullopt;
    Event e = parseEventObject(data->toObject());
    if (e.id.isEmpty()) return std::nullopt;
    return e;
}

const std::vector<std::pair<QString, QString>>& disciplines() {
    static const std::vector<std::pair<QString, QString>> list{
        {"SP", "Sprint"}, {"MD", "Střední trať"}, {"LD", "Dlouhá trať"}, {"UD", "Ultralong"}, {"KO", "Knock-out sprint"},
        {"NO", "Noční"}, {"RE", "Štafety"}, {"SR", "Sprintové štafety"}, {"TE", "Družstva"}, {"FO", "Volné pořadí kontrol"},
        {"MS", "Hromadný start"}, {"IN", "Indoor"}, {"TO", "TempO"}, {"ET", "Etapový závod"}, {"TC", "Soustředění"},
        {"STK", "Stacionární tréninkový kemp"}, {"AT", "Atletika"}};
    return list;
}

const std::vector<std::pair<QString, QString>>& levels() {
    static const std::vector<std::pair<QString, QString>> list{
        {"MČR", "Mistrovství ČR"}, {"ŽA", "Žebříček A"}, {"ŽB", "Žebříček B"}, {"OM", "Oblastní mistrovství"}, {"OŽ", "Oblastní žebříček"},
        {"ČP", "Český pohár"}, {"ČPŠ", "Český pohár štafet"}, {"ČLK", "Česká liga klubů"}, {"SC", "Sprint cup"}, {"WRE", "World ranking"},
        {"E", "Jednotlivá etapa"}, {"ET", "Etapový závod"}, {"REG", "Regionální závod"}, {"ZL", "Zimní liga"}, {"PS", "Přebor škol"},
        {"VET", "Veteraniáda ČR"}, {"OF", "Ostatní oficiální"}, {"OST", "Ostatní"}, {"TC", "Soustředění"}, {"STK", "Stacionární tréninkový kemp"}};
    return list;
}

bool isTraining(const QString& level, const QString& discipline) {
    static const QStringList codes{"TC", "STK", "SEM", "TR"};  // "TR" is not from ORIS
    return codes.contains(level, Qt::CaseInsensitive) || codes.contains(discipline, Qt::CaseInsensitive);
}

bool isNight(const QString& discipline) { return discipline.compare(QLatin1String("NO"), Qt::CaseInsensitive) == 0; }

std::optional<RunnerResult> parseResult(const QByteArray& json, const QString& registration, const QString& className) {
    const auto data = replyData(json);
    const QString wanted = registration.simplified().remove(QLatin1Char(' '));
    if (!data || wanted.isEmpty()) return std::nullopt;
    const QJsonObject rows = data->toObject();
    QJsonObject own;
    for (const QJsonValue& v : rows) {
        const QJsonObject row = v.toObject();
        if (text(row, "RegNo").remove(QLatin1Char(' ')).compare(wanted, Qt::CaseInsensitive) != 0) continue;
        const bool inClass = text(row, "ClassDesc").compare(className, Qt::CaseInsensitive) == 0;
        if (own.isEmpty() || inClass) own = row;
        if (inClass) break;
    }
    if (own.isEmpty()) return std::nullopt;

    RunnerResult r;
    r.className = text(own, "ClassDesc");
    // "Place" is "7.", empty (not classified) or "MS" (not competing); "Time" is "51:07", "DISK" or "DNS".
    const QString place = text(own, "Place"), time = text(own, "Time");
    bool isNumber = false;
    const int number = QString(place).remove(QLatin1Char('.')).toInt(&isNumber);
    if (isNumber && number > 0) r.result.place = number;
    r.result.timeS = database::parseDuration(time);
    r.result.lossS = database::parseDuration(text(own, "Loss").remove(QLatin1Char('+')));
    if (!r.result.lossS && r.result.place == 1) r.result.lossS = 0;
    if (!r.result.timeS) r.result.status = time;
    else if (!r.result.place) r.result.status = place;
    int starters = 0;
    for (const QJsonValue& v : rows)
        if (text(v.toObject(), "ClassDesc") == r.className && text(v.toObject(), "Time") != QLatin1String("DNS")) starters++;
    r.result.starters = starters;
    return r;
}

void inheritParentPositions(std::vector<Event>& events) {
    for (Event& e : events) {
        if (e.position || e.parentId.isEmpty()) continue;
        const auto parent = std::find_if(events.begin(), events.end(), [&e](const Event& p) { return p.id == e.parentId; });
        if (parent != events.end()) e.position = parent->position;
    }
}

QStringList missingParentIds(const std::vector<Event>& events) {
    QStringList ids;
    for (const Event& e : events) {
        if (e.cancelled || e.position || e.parentId.isEmpty() || ids.contains(e.parentId)) continue;
        const bool listed = std::any_of(events.begin(), events.end(), [&e](const Event& p) { return p.id == e.parentId; });
        if (!listed) ids << e.parentId;
    }
    return ids;
}

void rankEvents(std::vector<Event>& events, const LongLat& start) {
    std::erase_if(events, [](const Event& e) { return e.cancelled; });
    QSet<QString> parents;
    for (const Event& e : events)
        if (!e.parentId.isEmpty()) parents.insert(e.parentId);
    std::erase_if(events, [&parents](const Event& e) { return parents.contains(e.id); });
    for (Event& e : events) {
        e.distance.reset();
        if (e.position) e.distance = LinearAlgebraUtil::distancePointToPointLongLat(*e.position, start);
    }
    std::stable_sort(events.begin(), events.end(), [](const Event& a, const Event& b) {
        if (a.distance.has_value() != b.distance.has_value()) return a.distance.has_value();
        return a.distance && *a.distance < *b.distance;
    });
}

QStringList sameVenueIds(const std::vector<Event>& ranked) {
    QStringList ids;
    if (ranked.empty() || !ranked[0].distance) return ids;
    for (const Event& e : ranked) {
        if (!e.distance || *e.distance > kNearbyDistance || *e.distance - *ranked[0].distance > kSameVenueDistance) break;
        if (ids.size() < kMaxSameVenueEvents) ids << e.id;
    }
    if (ids.size() < 2) ids.clear();
    return ids;
}

int bestMatch(const std::vector<Event>& ranked, const QTime& routeStart) {
    if (ranked.empty() || !ranked[0].distance || *ranked[0].distance > kMaxMatchDistance) return -1;
    const QStringList candidates = sameVenueIds(ranked);
    int best = 0;
    int bestStart = -1;
    for (int i = 0; routeStart.isValid() && i < candidates.size(); i++) {
        const QTime& t = ranked[static_cast<size_t>(i)].startTime;
        if (!t.isValid()) continue;
        const int start = QTime(0, 0).secsTo(t);
        if (start <= QTime(0, 0).secsTo(routeStart) + kStartTimeMarginSeconds && start > bestStart) {
            best = i;
            bestStart = start;
        }
    }
    return best;
}

QString shortMapName(const QString& map) { return map.section(QLatin1Char(','), 0, 0).trimmed(); }

std::optional<int> mapScale(const QString& map) {
    static const QRegularExpression re(QStringLiteral("\\b1\\s*:\\s*(\\d{1,3}(?:[ .\\x{00a0}]\\d{3})+|\\d{3,6})(?!\\d)"));
    const auto m = re.match(map);
    if (!m.hasMatch()) return std::nullopt;
    static const QRegularExpression separators(QStringLiteral("\\D"));
    const int scale = m.captured(1).remove(separators).toInt();
    return scale >= 500 ? std::optional<int>(scale) : std::nullopt;
}

std::optional<double> contourInterval(const QString& map) {
    static const QRegularExpression re(QStringLiteral("\\b[eE]\\s*[=:]?\\s*(\\d{1,2}(?:[.,]\\d{1,2})?)\\s*m\\b"));
    const auto m = re.match(map);
    const double v = m.hasMatch() ? m.captured(1).replace(QLatin1Char(','), QLatin1Char('.')).toDouble() : 0.0;
    return v > 0.0 ? std::optional<double>(v) : std::nullopt;
}

std::optional<std::pair<QString, QString>> splitMapFileName(const QString& baseName, const QStringList& classes, const QString& mapName) {
    const QString name = baseName.simplified();
    // The longest match first: class names may contain spaces.
    QString category;
    for (const QString& c : classes)
        if (c.size() > category.size() && name.size() > c.size() + 1 && name.endsWith(QLatin1Char(' ') + c, Qt::CaseInsensitive)) category = c;
    if (category.isEmpty() && !mapName.isEmpty() && name.startsWith(mapName + QLatin1Char(' '), Qt::CaseInsensitive)) category = name.mid(mapName.size() + 1);
    if (category.isEmpty()) return std::nullopt;
    return std::make_pair(name.left(name.size() - category.size() - 1).trimmed(), category);
}

}  // namespace fr::oris
