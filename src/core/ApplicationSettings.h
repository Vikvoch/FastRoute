// Port of QuickRoute.BusinessEntities.ApplicationSettings.
//
// FastRoute: persisted as JSON (save()/load(), default file <AppDataLocation>/settings.json) instead of
// BinaryFormatter. Missing keys fall back to the defaults.
//
// Settings whose types belong to other modules are kept as opaque JSON objects here so that this class
// does not depend on them; the owners convert them:
//   exportKmlPropertiesJson()              <-> fr::exporters::KmlProperties
//   exportKmlMultipleFilePropertiesJson()  <-> fr::exporters::KmlMultipleFileExporterProperties
//   exportRouteDataSettingsJson()          <-> fr::exporters::ExportRouteDataSettings
// Route property types (C# System.Type of a RouteProperty subclass) are identified by their C# class
// name, e.g. "LapNumber", "ElapsedTime", "AverageRoutePace".
#pragma once

#include "core/Fwd.h"

#include <QJsonObject>
#include <QPoint>
#include <QSize>
#include <QString>

#include <map>
#include <optional>
#include <vector>

namespace fr {

// System.Windows.Forms.FormWindowState
enum class FormWindowState : int { Normal = 0, Minimized = 1, Maximized = 2 };

// C# SelectableRoutePropertyType, with the route property type given by its C# class name.
struct SelectableRoutePropertyTypeName {
    QString routePropertyType;
    bool selected = false;
    bool operator==(const SelectableRoutePropertyTypeName&) const = default;
};
using SelectableRoutePropertyTypeNameCollection = std::vector<SelectableRoutePropertyTypeName>;

class ApplicationSettings {
public:
    enum class FileDialogType : int { OpenDocument = 0, SaveDocument, ImportMapImage, ImportRoute, ExportImage, ExportFile };

    ApplicationSettings();

    const DocumentSettingsPtr& defaultDocumentSettings() const { return defaultDocumentSettings_; }
    void setDefaultDocumentSettings(const DocumentSettingsPtr& v) { defaultDocumentSettings_ = v; }

    const QSize& windowSize() const { return windowSize_; }
    void setWindowSize(const QSize& v) { windowSize_ = v; }
    const QPoint& windowLocation() const { return windowLocation_; }
    void setWindowLocation(const QPoint& v) { windowLocation_ = v; }
    FormWindowState windowState() const { return windowState_; }
    void setWindowState(FormWindowState v) { windowState_ = v; }

    int histogramHeight() const { return histogramHeight_; }
    void setHistogramHeight(int v) { histogramHeight_ = v; }

    // CultureInfo name (e.g. "sv-SE"); empty = not set (null).
    const QString& uiCulture() const { return uiCulture_; }
    void setUiCulture(const QString& v) { uiCulture_ = v; }

    bool autoAdjustColorRangeInterval() const { return autoAdjustColorRangeInterval_; }
    void setAutoAdjustColorRangeInterval(bool v) { autoAdjustColorRangeInterval_ = v; }

    std::vector<PublishMapSettingsItemPtr>& publishMapSettings() { return publishMapSettings_; }
    const std::vector<PublishMapSettingsItemPtr>& publishMapSettings() const { return publishMapSettings_; }
    void setPublishMapSettings(const std::vector<PublishMapSettingsItemPtr>& v) { publishMapSettings_ = v; }

    std::vector<QString>& recentDocumentFileNames() { return recentDocumentFileNames_; }
    const std::vector<QString>& recentDocumentFileNames() const { return recentDocumentFileNames_; }
    void setRecentDocumentFileNames(const std::vector<QString>& v) { recentDocumentFileNames_ = v; }
    std::vector<QString>& recentMapImageFileNames() { return recentMapImageFileNames_; }
    const std::vector<QString>& recentMapImageFileNames() const { return recentMapImageFileNames_; }
    void setRecentMapImageFileNames(const std::vector<QString>& v) { recentMapImageFileNames_ = v; }
    std::vector<QString>& recentRouteFileNames() { return recentRouteFileNames_; }
    const std::vector<QString>& recentRouteFileNames() const { return recentRouteFileNames_; }
    void setRecentRouteFileNames(const std::vector<QString>& v) { recentRouteFileNames_ = v; }

    // Opaque JSON for settings classes owned by the exporters module (see top of file).
    const QJsonObject& exportKmlPropertiesJson() const { return exportKmlPropertiesJson_; }
    void setExportKmlPropertiesJson(const QJsonObject& v) { exportKmlPropertiesJson_ = v; }
    const QJsonObject& exportKmlMultipleFilePropertiesJson() const { return exportKmlMultipleFilePropertiesJson_; }
    void setExportKmlMultipleFilePropertiesJson(const QJsonObject& v) { exportKmlMultipleFilePropertiesJson_ = v; }
    const QJsonObject& exportRouteDataSettingsJson() const { return exportRouteDataSettingsJson_; }
    void setExportRouteDataSettingsJson(const QJsonObject& v) { exportRouteDataSettingsJson_ = v; }

    bool rightPanelVisible() const;
    void setRightPanelVisible(bool v) { rightPanelVisible_ = v; }
    bool bottomPanelVisible() const;
    void setBottomPanelVisible(bool v) { bottomPanelVisible_ = v; }
    // FastRoute: the split times show only the basic columns unless expanded.
    bool allLapColumnsVisible() const { return allLapColumnsVisible_; }
    void setAllLapColumnsVisible(bool v) { allLapColumnsVisible_ = v; }
    // Legacy flag (false only for very old settings files); when false the panel getters reset both panels to visible.
    bool panelSettingsUpdated() const { return panelSettingsUpdated_; }
    void setPanelSettingsUpdated(bool v) { panelSettingsUpdated_ = v; }

    double exportImageQuality() const { return exportImageQuality_; }
    void setExportImageQuality(double v) { exportImageQuality_ = v; }
    double exportImagePercentualImageSize() const { return exportImagePercentualImageSize_; }
    void setExportImagePercentualImageSize(double v) { exportImagePercentualImageSize_ = v; }

    std::vector<SessionPersonPtr>& recentPersons() { return recentPersons_; }
    const std::vector<SessionPersonPtr>& recentPersons() const { return recentPersons_; }
    void setRecentPersons(const std::vector<SessionPersonPtr>& v) { recentPersons_ = v; }

    std::vector<QString>& dontRemindAboutVersions() { return dontRemindAboutVersions_; }
    const std::vector<QString>& dontRemindAboutVersions() const { return dontRemindAboutVersions_; }
    void setDontRemindAboutVersions(const std::vector<QString>& v) { dontRemindAboutVersions_ = v; }

    // FastRoute: check GitHub Releases for a newer version at startup (at most once a day).
    bool checkForUpdates() const { return checkForUpdates_; }
    void setCheckForUpdates(bool v) { checkForUpdates_ = v; }
    // FastRoute: time of the last automatic update check (ISO 8601 UTC), empty if never.
    const QString& lastUpdateCheck() const { return lastUpdateCheck_; }
    void setLastUpdateCheck(const QString& v) { lastUpdateCheck_ = v; }

    // FastRoute: the event database (core/EventDatabase.h), empty until chosen.
    const QString& databaseFolder() const { return databaseFolder_; }
    void setDatabaseFolder(const QString& v) { databaseFolder_ = v; }
    // FastRoute: the user's registration number, to find their result in ORIS. Only compared locally, never sent.
    const QString& orisRegistration() const { return orisRegistration_; }
    void setOrisRegistration(const QString& v) { orisRegistration_ = v; }
    // FastRoute: the event database website and the token for uploading to it (encrypted in the file, see SecretText.h).
    const QString& databaseUrl() const { return databaseUrl_; }
    void setDatabaseUrl(const QString& v) { databaseUrl_ = v; }
    QString databaseToken() const;
    void setDatabaseToken(const QString& v);

    std::map<FileDialogType, QString>& initialFolders() { return initialFolders_; }
    const std::map<FileDialogType, QString>& initialFolders() const { return initialFolders_; }
    void setInitialFolders(const std::map<FileDialogType, QString>& v) { initialFolders_ = v; }

    static SelectableRoutePropertyTypeNameCollection availableLapPropertyTypes();
    static SelectableRoutePropertyTypeNameCollection availableMomentaneousInfoPropertyTypes();

    // Getter semantics as in the original: empty -> defaults; lap types de-duplicated; momentaneous info
    // types completed with newly available types.
    SelectableRoutePropertyTypeNameCollection& lapPropertyTypes();
    void setLapPropertyTypes(const SelectableRoutePropertyTypeNameCollection& v) { lapPropertyTypes_ = v; }
    SelectableRoutePropertyTypeNameCollection& momentaneousInfoPropertyTypes();
    void setMomentaneousInfoPropertyTypes(const SelectableRoutePropertyTypeNameCollection& v) { momentaneousInfoPropertyTypes_ = v; }

    void addRecentDocumentFileName(const QString& fileName, int maxNoOfItems = 0);
    void addRecentMapImageFileName(const QString& fileName, int maxNoOfItems = 0);
    void addRecentRouteFileName(const QString& fileName, int maxNoOfItems = 0);
    void addRecentPerson(const SessionPersonPtr& person);

    // Deep copy.
    ApplicationSettingsPtr copy() const;

    QJsonObject toJson() const;
    static ApplicationSettingsPtr fromJson(const QJsonObject& o);

    // <QStandardPaths::AppDataLocation>/settings.json (".../FastRoute/settings.json" when the application
    // name is "FastRoute").
    static QString settingsFileName();
    // Returns false on I/O error. Creates the directory if needed.
    bool save(const QString& fileName = settingsFileName()) const;
    // Like Util.LoadSettings(): returns default settings if the file does not exist or cannot be read.
    static ApplicationSettingsPtr load(const QString& fileName = settingsFileName());

    static QString toString(FileDialogType t);
    static std::optional<FileDialogType> fileDialogTypeFromString(const QString& s);

private:
    void updatePanelSettings() const;

    DocumentSettingsPtr defaultDocumentSettings_;
    QSize windowSize_ = QSize(0, 0);
    QPoint windowLocation_ = QPoint(0, 0);
    FormWindowState windowState_ = FormWindowState::Normal;
    int histogramHeight_ = 120;
    std::vector<QString> recentDocumentFileNames_;
    QString uiCulture_;
    bool autoAdjustColorRangeInterval_ = true;
    std::vector<PublishMapSettingsItemPtr> publishMapSettings_;
    std::vector<QString> recentMapImageFileNames_;
    std::vector<QString> recentRouteFileNames_;
    QJsonObject exportKmlPropertiesJson_;
    QJsonObject exportKmlMultipleFilePropertiesJson_;
    mutable bool rightPanelVisible_ = true;
    mutable bool bottomPanelVisible_ = true;
    mutable bool panelSettingsUpdated_ = true;
    bool allLapColumnsVisible_ = false;
    double exportImagePercentualImageSize_ = 1.0;
    double exportImageQuality_ = 0.8;
    std::vector<SessionPersonPtr> recentPersons_;
    std::vector<QString> dontRemindAboutVersions_;
    bool checkForUpdates_ = true;
    QString lastUpdateCheck_;
    QString databaseFolder_;
    QString orisRegistration_;
    QString databaseUrl_;
    QString protectedDatabaseToken_;
    std::map<FileDialogType, QString> initialFolders_;
    QJsonObject exportRouteDataSettingsJson_;
    SelectableRoutePropertyTypeNameCollection lapPropertyTypes_;
    SelectableRoutePropertyTypeNameCollection momentaneousInfoPropertyTypes_;
};

}  // namespace fr
