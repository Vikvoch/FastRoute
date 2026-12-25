// FastRoute: "Add event" (no counterpart in QuickRoute). Takes one or more map images and a route file, looks the event up
// in ORIS by the date and start position of the route, and creates the event's folder in the event database
// (core/EventDatabase.h). The caller opens the created files. Also edits the event.json of an existing folder.
#pragma once

#include "core/EventDatabase.h"
#include "core/Fwd.h"
#include "core/OrisEvents.h"
#include "core/importers/ImportersFwd.h"

#include <QDialog>
#include <QSet>

#include <functional>
#include <vector>

class QCheckBox;
class QComboBox;
class QDateEdit;
class QLabel;
class QLineEdit;
class QPushButton;

namespace fr::ui {

class OrisClient;

class AddEventForm : public QDialog {
    Q_OBJECT
public:
    explicit AddEventForm(const ApplicationSettingsPtr& applicationSettings, QWidget* parent = nullptr);

    // Edits the event.json of the folder instead of adding an event. False if it cannot be read (the error has
    // been shown).
    bool editEvent(const QString& folder);
    // Describes an open file that has no event.json. `folder` is asked for on Save and says where to write it;
    // an empty folder keeps the window open. `mapName` is the file name the map name and category are taken from.
    void describeEvent(const database::EventInfo& info, const QString& mapName, const std::function<QString()>& folder);

    // For editEvent() and describeEvent(): `document` gives the file name of the open document, and `openMap` opens another
    // map of the event, given the path of its document.
    void setOpenDocument(const std::function<QString()>& document, const std::function<void(const QString&)>& openMap);
    // Links map images and documents to the edited event on Save.
    void linkMaps(const QStringList& fileNames);
    // The documents to create for the images linked on Save.
    const QStringList& addedMaps() const { return addedMaps_; }

    // Whether the file can be a map image or a route.
    static bool isSupportedFile(const QString& fileName);
    // Takes the map images and route files among the files; the same as dropping them on the window.
    void addFiles(const std::vector<QString>& fileNames);
    // Valid after exec() == Accepted.
    const database::CreatedEvent& createdEvent() const { return createdEvent_; }
    const importers::ImportResultPtr& importedRoute() const { return importedRoute_; }

    // Lets the user choose the database folder and saves it in the settings. False if cancelled.
    static bool chooseDatabaseFolder(const ApplicationSettingsPtr& applicationSettings, QWidget* parent);

protected:
    void dragEnterEvent(QDragEnterEvent* e) override;
    void dropEvent(QDropEvent* e) override;

private:
    void setMapFiles(QStringList fileNames);
    void setRouteFile(const QString& fileName);
    void browseMap();
    void browseRoute();
    void search();
    void eventsFound(const std::vector<oris::Event>& events, int best);
    void eventLoaded(const oris::Event& event);
    void resultLoaded(const QString& eventId, const std::optional<oris::RunnerResult>& result);
    void loadResult();
    // Loads the course and the result again, replacing what is in the fields.
    void refresh();
    void fillCourse();
    // Links to the splits of the class in ORIS, unless the user has entered another link.
    void fillResultsUrl();
    void fillResult(const database::Result& result);
    void setType(const QString& level, const QString& discipline);
    // Fills the fields from the event selected in the list, except those the user has typed in.
    void applySelectedEvent();
    void fillMapFields();
    const oris::Event* selectedEvent() const;
    void setField(QWidget* field, const QString& text);
    database::EventInfo info() const;
    void updateUi();
    bool editing() const { return !editFolder_.isEmpty(); }
    void create();
    bool describing() const { return static_cast<bool>(describedFolder_); }
    void hideAddOnly();
    void saveChanges();
    void browseMapsToLink();
    void showMaps();
    // Applies what was changed in the list of maps to the event.json.
    void saveMaps(const QString& folder);

    ApplicationSettingsPtr applicationSettings_;
    OrisClient* oris_ = nullptr;
    std::vector<oris::Event> events_;
    oris::Event details_;        // of the selected event; empty id until loaded
    QSet<QWidget*> edited_;      // fields the user has typed in
    QString mapSource_;
    QStringList moreMaps_;       // after a map exchange
    QString routeSource_;
    importers::ImportResultPtr importedRoute_;
    QDateTime startTime_;
    std::optional<LongLat> startPosition_;
    QString message_;
    bool refreshing_ = false;    // refresh() says how it went; loading by itself is silent
    database::CreatedEvent createdEvent_;
    std::function<QString()> describedFolder_;  // describeEvent() only
    // Editing only:
    QString editFolder_;
    std::function<QString()> openDocument_;
    std::function<void(const QString&)> openMap_;
    QStringList mapsToLink_;     // files
    QStringList mapsToRemove_;   // documents
    QStringList addedMaps_;
    QWidget* mapList_ = nullptr;
    QPushButton* linkMaps_ = nullptr;
    database::EventInfo original_;
    oris::Event current_;        // the event's ORIS event, kept whether or not a search finds it

    QLabel* dropLabel_ = nullptr;
    QLineEdit* mapFile_ = nullptr;
    QLineEdit* routeFile_ = nullptr;
    QComboBox* match_ = nullptr;
    QLabel* orisLink_ = nullptr;
    QDateEdit* date_ = nullptr;
    QLineEdit* name_ = nullptr;
    QLineEdit* place_ = nullptr;
    QComboBox* level_ = nullptr;
    QComboBox* discipline_ = nullptr;
    QLineEdit* organiser_ = nullptr;
    QLineEdit* region_ = nullptr;
    QLineEdit* mapName_ = nullptr;
    QComboBox* category_ = nullptr;
    QComboBox* type_ = nullptr;
    QCheckBox* night_ = nullptr;
    QComboBox* sport_ = nullptr;
    QLineEdit* mapScale_ = nullptr;
    QLineEdit* contourInterval_ = nullptr;
    QLineEdit* courseLength_ = nullptr;
    QLineEdit* courseClimb_ = nullptr;
    QLineEdit* courseControls_ = nullptr;
    QLineEdit* resultPlace_ = nullptr;
    QLineEdit* resultStarters_ = nullptr;
    QLineEdit* resultTime_ = nullptr;
    QLineEdit* resultLoss_ = nullptr;
    QLineEdit* resultStatus_ = nullptr;
    QLineEdit* resultsUrl_ = nullptr;
    QPushButton* refresh_ = nullptr;
    QLineEdit* databaseFolder_ = nullptr;
    std::vector<QWidget*> addOnly_;  // hidden while editing
    QLabel* preview_ = nullptr;
    QLabel* status_ = nullptr;
    QPushButton* create_ = nullptr;
};

}  // namespace fr::ui
