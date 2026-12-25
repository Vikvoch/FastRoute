#include "core/ApplicationSettings.h"

#include "core/SecretText.h"
#include "core/DocumentSettings.h"
#include "core/PublishMapSettingsItem.h"
#include "core/SessionPerson.h"
#include "core/SettingsJson.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>
#include <iterator>

namespace fr {

namespace {
const char* const kFileDialogTypeNames[] = {"OpenDocument", "SaveDocument", "ImportMapImage",
                                            "ImportRoute",  "ExportImage",  "ExportFile"};

SelectableRoutePropertyTypeNameCollection makeCollection(std::initializer_list<std::pair<const char*, bool>> items) {
    SelectableRoutePropertyTypeNameCollection c;
    for (const auto& [name, selected] : items) c.push_back({QString::fromLatin1(name), selected});
    return c;
}

bool containsRoutePropertyType(const SelectableRoutePropertyTypeNameCollection& c, const QString& t) {
    return std::any_of(c.begin(), c.end(), [&](const SelectableRoutePropertyTypeName& s) { return s.routePropertyType == t; });
}

void addRecentFileName(const QString& fileName, std::vector<QString>& fileNames, int maxNoOfItems) {
    const QString lower = fileName.toLower();
    std::erase_if(fileNames, [&](const QString& s) { return s.toLower() == lower; });
    fileNames.insert(fileNames.begin(), fileName);
    if (maxNoOfItems > 0 && static_cast<int>(fileNames.size()) > maxNoOfItems) fileNames.resize(maxNoOfItems);
}

void addRecentPersonImpl(const SessionPersonPtr& person, std::vector<SessionPersonPtr>& persons, int maxNoOfItems) {
    const QString name = person->name().toLower();
    const QString club = person->club().toLower();
    std::erase_if(persons, [&](const SessionPersonPtr& p) { return p->name().toLower() == name && p->club().toLower() == club; });
    persons.insert(persons.begin(), person);
    if (maxNoOfItems > 0 && static_cast<int>(persons.size()) > maxNoOfItems) persons.resize(maxNoOfItems);
}

QJsonArray selectableToJson(const SelectableRoutePropertyTypeNameCollection& c) {
    QJsonArray a;
    for (const auto& s : c) {
        QJsonObject o;
        o["routePropertyType"] = s.routePropertyType;
        o["selected"] = s.selected;
        a.append(o);
    }
    return a;
}

SelectableRoutePropertyTypeNameCollection selectableFromJson(const QJsonValue& v) {
    SelectableRoutePropertyTypeNameCollection c;
    for (const QJsonValue& e : v.toArray()) {
        const QJsonObject o = e.toObject();
        const QString t = o.value("routePropertyType").toString();
        if (!t.isEmpty()) c.push_back({t, o.value("selected").toBool()});
    }
    return c;
}
}  // namespace

ApplicationSettings::ApplicationSettings() : defaultDocumentSettings_(std::make_shared<DocumentSettings>()) {}

QString ApplicationSettings::toString(FileDialogType t) {
    const int i = static_cast<int>(t);
    if (i < 0 || i >= static_cast<int>(std::size(kFileDialogTypeNames))) return QString::number(i);
    return QString::fromLatin1(kFileDialogTypeNames[i]);
}

std::optional<ApplicationSettings::FileDialogType> ApplicationSettings::fileDialogTypeFromString(const QString& s) {
    for (int i = 0; i < static_cast<int>(std::size(kFileDialogTypeNames)); i++)
        if (s == QLatin1String(kFileDialogTypeNames[i])) return static_cast<FileDialogType>(i);
    return std::nullopt;
}

void ApplicationSettings::updatePanelSettings() const {
    panelSettingsUpdated_ = true;
    rightPanelVisible_ = true;
    bottomPanelVisible_ = true;
}

bool ApplicationSettings::rightPanelVisible() const {
    if (!panelSettingsUpdated_) updatePanelSettings();
    return rightPanelVisible_;
}

bool ApplicationSettings::bottomPanelVisible() const {
    if (!panelSettingsUpdated_) updatePanelSettings();
    return bottomPanelVisible_;
}

SelectableRoutePropertyTypeNameCollection ApplicationSettings::availableLapPropertyTypes() {
    return makeCollection({
        {"LapNumber", true},
        {"ElapsedTime", true},
        {"StraightLineDistance", true},
        {"RouteDistance", true},
        {"AverageStraightLinePace", true},
        {"AverageRoutePace", true},
        {"RouteToStraightLine", true},
        {"AverageHeartRate", true},
        {"Ascent", true},
        {"Descent", true},
        {"ElapsedTimeFromStart", false},
        {"Time", false},
        {"CircleTimeAtStartOfSpan", false},
        {"CircleTimeAtEndOfSpan", false},
        {"StraightLineDistanceFromStart", false},
        {"RouteDistanceFromStart", false},
        {"RouteToStraightLineFromStart", false},
        {"AverageStraightLinePaceFromStart", false},
        {"AverageRoutePaceFromStart", false},
        {"Pace", false},
        {"AverageStraightLineSpeed", false},
        {"AverageStraightLineSpeedFromStart", false},
        {"AverageRouteSpeed", false},
        {"AverageRouteSpeedFromStart", false},
        {"Speed", false},
        {"AverageHeartRateFromStart", false},
        {"MinHeartRate", false},
        {"MinHeartRateFromStart", false},
        {"MaxHeartRate", false},
        {"MaxHeartRateFromStart", false},
        {"HeartRate", false},
        {"AltitudeDifference", false},
        {"AltitudeDifferenceFromStart", false},
        {"AscentFromStart", false},
        {"DescentFromStart", false},
        {"Inclination", false},
        {"AverageInclination", false},
        {"AverageInclinationFromStart", false},
        {"Altitude", false},
        {"AverageDirectionDeviationToNextLap", false},
        {"AverageDirectionDeviationToNextLapFromStart", false},
        {"DirectionDeviationToNextLap", false},
        {"Direction", false},
        {"Location", false},
        {"MapReadingDurationInSpan", false},
        {"MapReadingDurationFromStart", false},
        {"MapReadingPercentage", false},
        {"MapReadingPercentageFromStart", false},
        {"NumberOfMapReadings", false},
        {"NumberOfMapReadingsFromStart", false},
        {"AverageMapReadingTime", false},
        {"AverageMapReadingTimeFromStart", false},
        {"AverageTimeBetweenMapReadings", false},
        {"AverageTimeBetweenMapReadingsFromStart", false},
        {"AveragePaceWhenReadingMap", false},
        {"AveragePaceWhenReadingMapFromStart", false},
        {"AveragePaceWhenNotReadingMap", false},
        {"AveragePaceWhenNotReadingMapFromStart", false},
    });
}

SelectableRoutePropertyTypeNameCollection ApplicationSettings::availableMomentaneousInfoPropertyTypes() {
    return makeCollection({
        {"LapNumber", true},
        {"Time", true},
        {"ElapsedTime", true},
        {"ElapsedTimeFromStart", true},
        {"CircleTimeBackward", true},
        {"CircleTimeForward", true},
        {"StraightLineDistance", true},
        {"RouteDistance", true},
        {"RouteDistanceFromStart", true},
        {"Pace", true},
        {"Speed", true},
        {"HeartRate", true},
        {"Altitude", true},
        {"Inclination", true},
        {"AscentFromStart", true},
        {"DescentFromStart", true},
        {"DirectionDeviationToNextLap", true},
        {"Location", true},
        {"StraightLineDistanceFromStart", false},
        {"RouteToStraightLine", false},
        {"RouteToStraightLineFromStart", false},
        {"AverageStraightLinePace", false},
        {"AverageStraightLinePaceFromStart", false},
        {"AverageRoutePace", false},
        {"AverageRoutePaceFromStart", false},
        {"AverageStraightLineSpeed", false},
        {"AverageStraightLineSpeedFromStart", false},
        {"AverageRouteSpeed", false},
        {"AverageRouteSpeedFromStart", false},
        {"AverageHeartRate", false},
        {"AverageHeartRateFromStart", false},
        {"MinHeartRate", false},
        {"MinHeartRateFromStart", false},
        {"MaxHeartRate", false},
        {"MaxHeartRateFromStart", false},
        {"AltitudeDifference", false},
        {"AltitudeDifferenceFromStart", false},
        {"Ascent", false},
        {"Descent", false},
        {"AverageInclination", false},
        {"AverageInclinationFromStart", false},
        {"AverageDirectionDeviationToNextLap", false},
        {"AverageDirectionDeviationToNextLapFromStart", false},
        {"Direction", false},
        {"MapReadingState", false},
        {"MapReadingDuration", false},
        {"MapReadingDurationInSpan", false},
        {"MapReadingDurationFromStart", false},
        {"MapReadingPercentage", false},
        {"MapReadingPercentageFromStart", false},
        {"NumberOfMapReadings", false},
        {"NumberOfMapReadingsFromStart", false},
        {"AverageMapReadingTime", false},
        {"AverageMapReadingTimeFromStart", false},
        {"AverageTimeBetweenMapReadings", false},
        {"AverageTimeBetweenMapReadingsFromStart", false},
        {"AveragePaceWhenReadingMap", false},
        {"AveragePaceWhenReadingMapFromStart", false},
        {"AveragePaceWhenNotReadingMap", false},
        {"AveragePaceWhenNotReadingMapFromStart", false},
        {"PreviousMapReadingEnd", false},
        {"NextMapReadingStart", false},
    });
}

SelectableRoutePropertyTypeNameCollection& ApplicationSettings::lapPropertyTypes() {
    if (lapPropertyTypes_.empty()) lapPropertyTypes_ = availableLapPropertyTypes();
    SelectableRoutePropertyTypeNameCollection unique;
    for (const auto& item : lapPropertyTypes_)
        if (!containsRoutePropertyType(unique, item.routePropertyType)) unique.push_back(item);
    lapPropertyTypes_ = unique;
    return lapPropertyTypes_;
}

SelectableRoutePropertyTypeNameCollection& ApplicationSettings::momentaneousInfoPropertyTypes() {
    if (momentaneousInfoPropertyTypes_.empty()) {
        momentaneousInfoPropertyTypes_ = availableMomentaneousInfoPropertyTypes();
    } else {
        const auto available = availableMomentaneousInfoPropertyTypes();
        if (momentaneousInfoPropertyTypes_.size() < available.size()) {
            for (const auto& item : available)
                if (!containsRoutePropertyType(momentaneousInfoPropertyTypes_, item.routePropertyType))
                    momentaneousInfoPropertyTypes_.push_back(item);
        }
    }
    return momentaneousInfoPropertyTypes_;
}

void ApplicationSettings::addRecentDocumentFileName(const QString& fileName, int maxNoOfItems) {
    addRecentFileName(fileName, recentDocumentFileNames_, maxNoOfItems);
}

void ApplicationSettings::addRecentMapImageFileName(const QString& fileName, int maxNoOfItems) {
    addRecentFileName(fileName, recentMapImageFileNames_, maxNoOfItems);
}

void ApplicationSettings::addRecentRouteFileName(const QString& fileName, int maxNoOfItems) {
    addRecentFileName(fileName, recentRouteFileNames_, maxNoOfItems);
}

void ApplicationSettings::addRecentPerson(const SessionPersonPtr& person) {
    if (person && (person->name() != "" || person->club() != "")) addRecentPersonImpl(person, recentPersons_, 0);
}

ApplicationSettingsPtr ApplicationSettings::copy() const { return fromJson(toJson()); }

QJsonObject ApplicationSettings::toJson() const {
    QJsonObject o;
    o["version"] = 1;
    if (defaultDocumentSettings_) o["defaultDocumentSettings"] = defaultDocumentSettings_->toJson();
    o["windowSize"] = QJsonArray{windowSize_.width(), windowSize_.height()};
    o["windowLocation"] = QJsonArray{windowLocation_.x(), windowLocation_.y()};
    o["windowState"] = static_cast<int>(windowState_);
    o["histogramHeight"] = histogramHeight_;
    o["recentDocumentFileNames"] = json::fromStringList(recentDocumentFileNames_);
    o["uiCulture"] = uiCulture_;
    o["autoAdjustColorRangeInterval"] = autoAdjustColorRangeInterval_;
    QJsonArray pms;
    for (const auto& p : publishMapSettings_)
        if (p) pms.append(p->toJson());
    o["publishMapSettings"] = pms;
    o["recentMapImageFileNames"] = json::fromStringList(recentMapImageFileNames_);
    o["recentRouteFileNames"] = json::fromStringList(recentRouteFileNames_);
    o["exportKmlProperties"] = exportKmlPropertiesJson_;
    o["exportKmlMultipleFileProperties"] = exportKmlMultipleFilePropertiesJson_;
    o["rightPanelVisible"] = rightPanelVisible_;
    o["bottomPanelVisible"] = bottomPanelVisible_;
    o["panelSettingsUpdated"] = panelSettingsUpdated_;
    o["allLapColumnsVisible"] = allLapColumnsVisible_;
    o["exportImagePercentualImageSize"] = exportImagePercentualImageSize_;
    o["exportImageQuality"] = exportImageQuality_;
    QJsonArray persons;
    for (const auto& p : recentPersons_) {
        if (!p) continue;
        QJsonObject po;
        po["name"] = p->name();
        po["club"] = p->club();
        po["id"] = static_cast<qint64>(p->id());
        persons.append(po);
    }
    o["recentPersons"] = persons;
    o["dontRemindAboutVersions"] = json::fromStringList(dontRemindAboutVersions_);
    o["checkForUpdates"] = checkForUpdates_;
    o["lastUpdateCheck"] = lastUpdateCheck_;
    o["databaseFolder"] = databaseFolder_;
    o["orisRegistration"] = orisRegistration_;
    o["databaseUrl"] = databaseUrl_;
    o["databaseTokenProtected"] = protectedDatabaseToken_;
    QJsonObject folders;
    for (const auto& [type, folder] : initialFolders_) folders[toString(type)] = folder;
    o["initialFolders"] = folders;
    o["exportRouteDataSettings"] = exportRouteDataSettingsJson_;
    o["lapPropertyTypes"] = selectableToJson(lapPropertyTypes_);
    o["momentaneousInfoPropertyTypes"] = selectableToJson(momentaneousInfoPropertyTypes_);
    return o;
}

ApplicationSettingsPtr ApplicationSettings::fromJson(const QJsonObject& o) {
    auto s = std::make_shared<ApplicationSettings>();
    if (o.value("defaultDocumentSettings").isObject())
        s->defaultDocumentSettings_ = DocumentSettings::fromJson(o.value("defaultDocumentSettings").toObject());
    const QJsonArray ws = o.value("windowSize").toArray();
    if (ws.size() == 2) s->windowSize_ = QSize(ws[0].toInt(), ws[1].toInt());
    const QJsonArray wl = o.value("windowLocation").toArray();
    if (wl.size() == 2) s->windowLocation_ = QPoint(wl[0].toInt(), wl[1].toInt());
    const int state = json::toInt(o, "windowState", 0);
    s->windowState_ = (state >= 0 && state <= 2) ? static_cast<FormWindowState>(state) : FormWindowState::Normal;
    s->histogramHeight_ = json::toInt(o, "histogramHeight", 120);
    s->recentDocumentFileNames_ = json::toStringList(o.value("recentDocumentFileNames"));
    s->uiCulture_ = json::toString(o, "uiCulture", QString());
    s->autoAdjustColorRangeInterval_ = json::toBool(o, "autoAdjustColorRangeInterval", true);
    for (const QJsonValue& v : o.value("publishMapSettings").toArray())
        if (v.isObject()) s->publishMapSettings_.push_back(PublishMapSettingsItem::fromJson(v.toObject()));
    s->recentMapImageFileNames_ = json::toStringList(o.value("recentMapImageFileNames"));
    s->recentRouteFileNames_ = json::toStringList(o.value("recentRouteFileNames"));
    s->exportKmlPropertiesJson_ = o.value("exportKmlProperties").toObject();
    s->exportKmlMultipleFilePropertiesJson_ = o.value("exportKmlMultipleFileProperties").toObject();
    s->rightPanelVisible_ = json::toBool(o, "rightPanelVisible", true);
    s->bottomPanelVisible_ = json::toBool(o, "bottomPanelVisible", true);
    s->panelSettingsUpdated_ = json::toBool(o, "panelSettingsUpdated", true);
    s->allLapColumnsVisible_ = json::toBool(o, "allLapColumnsVisible", false);
    s->exportImagePercentualImageSize_ = json::toDouble(o, "exportImagePercentualImageSize", 1.0);
    s->exportImageQuality_ = json::toDouble(o, "exportImageQuality", 0.8);
    for (const QJsonValue& v : o.value("recentPersons").toArray()) {
        const QJsonObject po = v.toObject();
        auto p = std::make_shared<SessionPerson>();
        p->setName(po.value("name").toString(""));
        p->setClub(po.value("club").toString(""));
        p->setId(static_cast<uint32_t>(po.value("id").toInteger(0)));
        s->recentPersons_.push_back(p);
    }
    s->dontRemindAboutVersions_ = json::toStringList(o.value("dontRemindAboutVersions"));
    s->checkForUpdates_ = json::toBool(o, "checkForUpdates", true);
    s->lastUpdateCheck_ = json::toString(o, "lastUpdateCheck", QString());
    s->databaseFolder_ = json::toString(o, "databaseFolder", json::toString(o, "diaryFolder", QString()));  // former name
    s->orisRegistration_ = json::toString(o, "orisRegistration", QString());
    s->databaseUrl_ = json::toString(o, "databaseUrl", QString());
    s->protectedDatabaseToken_ = json::toString(o, "databaseTokenProtected", QString());
    const QJsonObject folders = o.value("initialFolders").toObject();
    for (auto it = folders.begin(); it != folders.end(); ++it)
        if (const auto type = fileDialogTypeFromString(it.key())) s->initialFolders_[*type] = it.value().toString();
    s->exportRouteDataSettingsJson_ = o.value("exportRouteDataSettings").toObject();
    s->lapPropertyTypes_ = selectableFromJson(o.value("lapPropertyTypes"));
    s->momentaneousInfoPropertyTypes_ = selectableFromJson(o.value("momentaneousInfoPropertyTypes"));
    return s;
}

QString ApplicationSettings::databaseToken() const { return secret::unprotect(protectedDatabaseToken_); }

void ApplicationSettings::setDatabaseToken(const QString& v) { protectedDatabaseToken_ = secret::protect(v); }

QString ApplicationSettings::settingsFileName() {
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath("settings.json");
}

bool ApplicationSettings::save(const QString& fileName) const {
    QDir().mkpath(QFileInfo(fileName).absolutePath());
    QSaveFile file(fileName);
    if (!file.open(QIODevice::WriteOnly)) return false;
    file.write(QJsonDocument(toJson()).toJson(QJsonDocument::Indented));
    return file.commit();
}

ApplicationSettingsPtr ApplicationSettings::load(const QString& fileName) {
    QFile file(fileName);
    if (!file.exists() || !file.open(QIODevice::ReadOnly)) return std::make_shared<ApplicationSettings>();
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) return std::make_shared<ApplicationSettings>();
    return fromJson(doc.object());
}

}  // namespace fr
