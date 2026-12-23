#include "ui/dialogs/AddEventForm.h"

#include "core/ApplicationSettings.h"
#include "core/Route.h"
#include "core/Waypoint.h"
#include "core/importers/ImportResult.h"
#include "core/importers/RouteFileFormat.h"
#include "core/importers/SupportedImportFormatManager.h"
#include "io/ImageLoader.h"
#include "ui/OrisClient.h"
#include "ui/widgets/DragDropManager.h"
#include "ui/widgets/FileSelectorControl.h"

#include <QComboBox>
#include <QDateEdit>
#include <QDialogButtonBox>
#include <QDir>
#include <QDragEnterEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QMimeData>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

namespace fr::ui {

namespace {

bool isRouteFile(const QString& fileName) {
    return importers::SupportedImportFormatManager::findRouteFileFormat(fileName) != nullptr;
}

bool isMapFile(const QString& fileName) {
    return io::supportedMapImageExtensions(true).contains(QFileInfo(fileName).suffix().toLower());
}

QString eventText(const oris::Event& e) {
    QStringList parts;
    for (const QString& s : {e.name, e.place, e.level})
        if (!s.isEmpty()) parts << s;
    if (e.distance) parts << QLocale().toString(*e.distance / 1000.0, 'f', 1) + QStringLiteral(" km");
    return parts.join(QStringLiteral(" \u00b7 "));
}

// The files are renamed after a folder rename: keeps the recent files lists valid.
void replaceFolder(std::vector<QString>& fileNames, const QString& from, const QString& to) {
    for (QString& f : fileNames) {
        const QString path = QDir::fromNativeSeparators(f);
        if (path.startsWith(from + QLatin1Char('/'), Qt::CaseInsensitive)) f = to + path.mid(from.size());
    }
}

}  // namespace

AddEventForm::AddEventForm(const ApplicationSettingsPtr& applicationSettings, QWidget* parent)
    : QDialog(parent), applicationSettings_(applicationSettings), oris_(new OrisClient(this)) {
    setWindowTitle(tr("Add event"));
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);
    setAcceptDrops(true);

    const auto edit = [this](const char* objectName) {
        auto* e = new QLineEdit(this);
        e->setObjectName(QLatin1String(objectName));
        e->setAcceptDrops(false);  // files dropped on a field go to the window
        return e;
    };
    const auto readOnlyEdit = [&edit](const char* objectName) {
        QLineEdit* e = edit(objectName);
        e->setReadOnly(true);
        e->setFocusPolicy(Qt::ClickFocus);
        return e;
    };

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(8);

    // --- Files
    auto* drop = new QFrame(this);
    drop->setObjectName("dropArea");
    drop->setStyleSheet(QStringLiteral("QFrame#dropArea { border: 1px dashed #B9C1CA; border-radius: 6px; }"));
    auto* files = new QGridLayout(drop);
    files->setContentsMargins(10, 8, 10, 10);
    files->setSpacing(6);
    dropLabel_ = new QLabel(tr("Drop a map image and a route file here"), drop);
    dropLabel_->setAlignment(Qt::AlignCenter);
    files->addWidget(dropLabel_, 0, 0, 1, 3);
    mapFile_ = readOnlyEdit("mapFile");
    routeFile_ = readOnlyEdit("routeFile");
    auto* browseMap = new QPushButton(tr("Browse..."), drop);
    auto* browseRoute = new QPushButton(tr("Browse..."), drop);
    files->addWidget(new QLabel(tr("Map"), drop), 1, 0);
    files->addWidget(mapFile_, 1, 1);
    files->addWidget(browseMap, 1, 2);
    files->addWidget(new QLabel(tr("Route"), drop), 2, 0);
    files->addWidget(routeFile_, 2, 1);
    files->addWidget(browseRoute, 2, 2);
    layout->addWidget(drop);

    // --- Event
    auto* grid = new QGridLayout();
    grid->setHorizontalSpacing(8);
    grid->setVerticalSpacing(6);
    match_ = new QComboBox(this);
    match_->setObjectName("match");
    match_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    match_->setMinimumContentsLength(45);
    match_->setEnabled(false);
    orisLink_ = new QLabel(this);
    orisLink_->setObjectName("orisLink");
    orisLink_->setTextFormat(Qt::RichText);
    orisLink_->setOpenExternalLinks(true);
    auto* matchRow = new QWidget(this);
    auto* matchLayout = new QHBoxLayout(matchRow);
    matchLayout->setContentsMargins(0, 0, 0, 0);
    matchLayout->setSpacing(8);
    matchLayout->addWidget(match_, 1);
    matchLayout->addWidget(orisLink_);
    date_ = new QDateEdit(QDate::currentDate(), this);
    date_->setObjectName("date");
    date_->setCalendarPopup(true);
    date_->setKeyboardTracking(false);
    name_ = edit("name");
    place_ = edit("place");
    level_ = edit("level");
    discipline_ = edit("discipline");
    organiser_ = edit("organiser");
    region_ = edit("region");
    mapName_ = edit("mapName");
    category_ = new QComboBox(this);
    category_->setObjectName("category");
    category_->setEditable(true);
    category_->setInsertPolicy(QComboBox::NoInsert);
    category_->setAcceptDrops(false);
    category_->lineEdit()->setAcceptDrops(false);
    const auto addField = [this, grid](int row, int column, const QString& caption, QWidget* field, int span = 1) {
        auto* label = new QLabel(caption, this);
        label->setBuddy(field);
        grid->addWidget(label, row, column);
        grid->addWidget(field, row, column + 1, 1, span);
    };
    addField(0, 0, tr("ORIS event"), matchRow, 3);
    addField(1, 0, tr("Event name"), name_, 3);
    addField(2, 0, tr("Location", "event"), place_, 3);
    addField(3, 0, tr("Organiser"), organiser_, 3);
    addField(4, 0, tr("Region"), region_, 3);
    addField(5, 0, tr("Date"), date_);
    addField(5, 2, tr("Event level"), level_);
    addField(6, 0, tr("Discipline"), discipline_);
    addField(6, 2, tr("Category"), category_);
    addField(7, 0, tr("Map name"), mapName_, 3);
    grid->setColumnStretch(1, 1);
    grid->setColumnStretch(3, 1);
    layout->addLayout(grid);

    // --- Folder
    auto* folderRow = new QHBoxLayout();
    folderRow->setSpacing(8);
    databaseFolder_ = readOnlyEdit("databaseFolder");
    databaseFolder_->setText(QDir::toNativeSeparators(applicationSettings_->databaseFolder()));
    auto* browseDatabase = new QPushButton(tr("Browse..."), this);
    auto* databaseLabel = new QLabel(tr("Database folder"), this);
    folderRow->addWidget(databaseLabel);
    folderRow->addWidget(databaseFolder_, 1);
    folderRow->addWidget(browseDatabase);
    layout->addLayout(folderRow);
    preview_ = new QLabel(this);
    preview_->setObjectName("preview");
    preview_->setTextFormat(Qt::PlainText);
    preview_->setWordWrap(true);
    layout->addWidget(preview_);
    status_ = new QLabel(this);
    status_->setObjectName("status");
    status_->setTextFormat(Qt::PlainText);
    status_->setWordWrap(true);
    layout->addWidget(status_);
    layout->addStretch(1);

    auto* buttons = new QDialogButtonBox(this);
    create_ = buttons->addButton(tr("Create"), QDialogButtonBox::AcceptRole);
    create_->setObjectName("create");
    create_->setDefault(true);
    buttons->addButton(tr("Cancel"), QDialogButtonBox::RejectRole);
    layout->addWidget(buttons);
    for (QPushButton* b : {browseMap, browseRoute, browseDatabase}) b->setAutoDefault(false);
    addOnly_ = {dropLabel_, browseMap, browseRoute, databaseLabel, databaseFolder_, browseDatabase, preview_};

    connect(browseMap, &QPushButton::clicked, this, &AddEventForm::browseMap);
    connect(browseRoute, &QPushButton::clicked, this, &AddEventForm::browseRoute);
    connect(browseDatabase, &QPushButton::clicked, this, [this] {
        if (!chooseDatabaseFolder(applicationSettings_, this)) return;
        databaseFolder_->setText(QDir::toNativeSeparators(applicationSettings_->databaseFolder()));
        updateUi();
    });
    connect(buttons, &QDialogButtonBox::accepted, this, &AddEventForm::create);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(date_, &QDateEdit::dateChanged, this, [this] { search(); });
    connect(match_, &QComboBox::activated, this, [this] {
        if (editing()) {
            const oris::Event* selected = selectedEvent();
            current_ = selected ? *selected : oris::Event();
            if (!selected) {  // only removes the link to ORIS
                updateUi();
                return;
            }
        }
        // An explicit choice replaces what was typed.
        for (QWidget* w : {name_, place_, level_, discipline_, organiser_, region_}) edited_.remove(w);
        applySelectedEvent();
    });
    for (QLineEdit* e : {name_, place_, level_, discipline_, organiser_, region_, mapName_}) {
        connect(e, &QLineEdit::textEdited, this, [this, e] { edited_.insert(e); });
        connect(e, &QLineEdit::textChanged, this, [this] { updateUi(); });
    }
    connect(category_->lineEdit(), &QLineEdit::textEdited, this, [this] { edited_.insert(category_); });
    connect(category_, &QComboBox::activated, this, [this] { edited_.insert(category_); });
    connect(category_, &QComboBox::currentTextChanged, this, [this] { updateUi(); });
    connect(oris_, &OrisClient::eventsFound, this, &AddEventForm::eventsFound);
    connect(oris_, &OrisClient::eventLoaded, this, &AddEventForm::eventLoaded);
    connect(oris_, &OrisClient::searchFailed, this, [this] {
        eventsFound({}, -1);
        message_ = tr("ORIS could not be reached. Fill in the event yourself.");
        updateUi();
    });

    updateUi();
}

bool AddEventForm::chooseDatabaseFolder(const ApplicationSettingsPtr& settings, QWidget* parent) {
    const QString folder = QFileDialog::getExistingDirectory(parent, tr("Database folder"), settings->databaseFolder());
    if (folder.isEmpty()) return false;
    settings->setDatabaseFolder(folder);
    settings->save();
    return true;
}

void AddEventForm::hideAddOnly() {
    setWindowTitle(tr("Edit event"));
    setAcceptDrops(false);
    create_->setText(tr("Save"));
    for (QWidget* w : addOnly_) w->hide();
    mapFile_->parentWidget()->setStyleSheet(QString());  // no drop area
    mapFile_->parentWidget()->setVisible(!original_.mapFile.isEmpty() || !original_.routeFile.isEmpty());
    mapFile_->setText(original_.mapFile);
    routeFile_->setText(original_.routeFile);
    startTime_ = original_.startTime;
    startPosition_ = original_.startPosition;
    if (original_.date.isValid()) {
        const QSignalBlocker blocker(date_);
        date_->setDate(original_.date);
    }
}

void AddEventForm::describeEvent(const database::EventInfo& info, const QString& mapName, const std::function<QString()>& folder) {
    original_ = info;
    describedFolder_ = folder;
    mapSource_ = mapName;
    hideAddOnly();
    fillMapFields();
    search();
    adjustSize();
}

bool AddEventForm::editEvent(const QString& folder) {
    try {
        original_ = database::readEvent(folder);
    } catch (const fr::Exception& e) {
        QMessageBox::critical(parentWidget(), tr("Edit event"), e.message());
        return false;
    }
    editFolder_ = folder;
    hideAddOnly();
    current_.id = original_.orisId;
    current_.name = original_.name;
    current_.place = original_.location;
    current_.level = original_.level;
    current_.discipline = original_.discipline;
    current_.organiser = original_.organiser;
    current_.region = original_.region;
    setField(name_, original_.name);
    setField(place_, original_.location);
    setField(level_, original_.level);
    setField(discipline_, original_.discipline);
    setField(organiser_, original_.organiser);
    setField(region_, original_.region);
    setField(mapName_, original_.mapName);
    setField(category_, original_.category);
    // Nothing is replaced unless another event is chosen; only a missing region is filled in.
    for (QWidget* w : std::initializer_list<QWidget*>{name_, place_, level_, discipline_, organiser_, mapName_, category_}) edited_.insert(w);
    if (!original_.region.isEmpty()) edited_.insert(region_);
    eventsFound({}, -1);
    search();
    adjustSize();
    return true;
}

// --- Files -------------------------------------------------------------------------------------------------------

void AddEventForm::dragEnterEvent(QDragEnterEvent* e) {
    if (!DragDropManager::hasFiles(e->mimeData())) return;
    e->setDropAction(Qt::CopyAction);  // the files are never moved
    e->accept();
}

void AddEventForm::dropEvent(QDropEvent* e) {
    e->setDropAction(Qt::CopyAction);
    e->accept();
    // Deferred so that the drag source is not blocked while the files are read or a dialog shows.
    QTimer::singleShot(0, this, [this, files = DragDropManager().getDroppedFileNames(e->mimeData())] { addFiles(files); });
}

bool AddEventForm::isSupportedFile(const QString& fileName) { return isMapFile(fileName) || isRouteFile(fileName); }

void AddEventForm::addFiles(const std::vector<QString>& fileNames) {
    QStringList unsupported;
    QString map, route;
    std::vector<QString> either;  // KMZ and QuickRoute JPEG files can be both
    for (const QString& f : fileNames) {
        const bool isFile = QFileInfo(f).isFile();
        const bool asMap = isFile && isMapFile(f), asRoute = isFile && isRouteFile(f);
        if (asMap && asRoute) either.push_back(f);
        else if (asMap) map = f;
        else if (asRoute) route = f;
        else unsupported << (isFile ? QFileInfo(f).fileName() : f);
    }
    for (const QString& f : either) (map.isEmpty() ? map : route) = f;
    if (!map.isEmpty()) setMapFile(map);
    if (!route.isEmpty()) setRouteFile(route);
    if (!unsupported.isEmpty()) {
        message_ = tr("Not a map image or route file: %1").arg(unsupported.join(QStringLiteral(", ")));
        updateUi();
    }
}

void AddEventForm::browseMap() {
    const QString f = QFileDialog::getOpenFileName(this, tr("Map image"), QFileInfo(mapSource_).absolutePath(), io::mapImageFileDialogFilter());
    if (!f.isEmpty()) setMapFile(f);
}

void AddEventForm::browseRoute() {
    QStringList filters;
    for (const auto& format : importers::SupportedImportFormatManager::getSupportedRouteFileFormats()) filters << format->fileFilter();
    const QString f = QFileDialog::getOpenFileName(this, tr("Route"), QFileInfo(routeSource_.isEmpty() ? mapSource_ : routeSource_).absolutePath(),
                                                   winFormsFilterToQtFilters(filters.join(QLatin1Char('|'))).join(QStringLiteral(";;")));
    if (!f.isEmpty()) setRouteFile(f);
}

void AddEventForm::setMapFile(const QString& fileName) {
    mapSource_ = fileName;
    mapFile_->setText(QDir::toNativeSeparators(fileName));
    fillMapFields();
    updateUi();
}

void AddEventForm::setRouteFile(const QString& fileName) {
    const importers::RouteFileFormatPtr format = importers::SupportedImportFormatManager::findRouteFileFormat(fileName);
    importers::ImportResultPtr result;
    WaypointPtr first;
    try {
        if (format) {
            const importers::IRouteFileImporterPtr& importer = format->importer();
            importer->setFileName(fileName);
            if (importer->showPreImportDialogs() != QDialog::Accepted) return;  // no activity chosen
            importer->import();
            result = importer->importResult();
        }
        if (result && result->succeeded() && result->route()) first = result->route()->firstWaypoint();
    } catch (const std::exception&) {
    }
    if (!first) {
        message_ = tr("The route file has no route with times: %1").arg(QFileInfo(fileName).fileName());
        updateUi();
        return;
    }
    routeSource_ = fileName;
    importedRoute_ = result;
    routeFile_->setText(QDir::toNativeSeparators(fileName));
    startTime_ = first->time().toLocalTime().toQDateTime();
    startPosition_ = first->longLat();
    {
        const QSignalBlocker blocker(date_);
        date_->setDate(startTime_.date());
    }
    search();
}

// --- ORIS --------------------------------------------------------------------------------------------------------

void AddEventForm::search() {
    if (!startPosition_) {
        updateUi();
        return;
    }
    if (!editing()) {
        // The old matches do not belong to this date or route.
        eventsFound({}, -1);
        match_->clear();
    }
    message_ = tr("Searching ORIS...");
    updateUi();
    oris_->findEvents(date_->date(), *startPosition_, startTime_.time());
}

void AddEventForm::eventsFound(const std::vector<oris::Event>& events, int best) {
    events_ = events;
    if (editing()) {
        // The event stays the one in the file until another is chosen.
        const auto it = std::find_if(events_.begin(), events_.end(), [this](const oris::Event& e) { return e.id == current_.id; });
        best = current_.id.isEmpty() ? -1 : static_cast<int>(it - events_.begin());
        if (best >= 0 && it == events_.end()) {
            events_.insert(events_.begin(), current_);
            best = 0;
        }
    }
    {
        const QSignalBlocker blocker(match_);
        match_->clear();
        for (const oris::Event& e : events_) match_->addItem(eventText(e));
        match_->addItem(tr("No ORIS event"));
        match_->setCurrentIndex(best >= 0 ? best : match_->count() - 1);
        match_->setEnabled(!events_.empty());
    }
    message_ = best >= 0 || editing() ? QString() : tr("No ORIS event found near the start. Fill in the event yourself.");
    applySelectedEvent();
}

const oris::Event* AddEventForm::selectedEvent() const {
    const int i = match_->currentIndex();
    return i >= 0 && i < static_cast<int>(events_.size()) ? &events_[static_cast<size_t>(i)] : nullptr;
}

void AddEventForm::setField(QWidget* field, const QString& text) {
    if (edited_.contains(field)) return;
    if (auto* combo = qobject_cast<QComboBox*>(field)) combo->setEditText(text);
    else if (auto* e = qobject_cast<QLineEdit*>(field)) {
        e->setText(text);
        e->setCursorPosition(0);
    }
}

void AddEventForm::applySelectedEvent() {
    const oris::Event* selected = selectedEvent();
    const oris::Event e = selected ? *selected : oris::Event();
    if (selected) message_.clear();
    details_ = oris::Event();
    setField(name_, e.name);
    setField(place_, e.place);
    setField(level_, e.level);
    setField(discipline_, e.discipline);
    setField(organiser_, e.organiser);
    setField(region_, e.region);
    fillMapFields();
    updateUi();
    if (selected) oris_->loadEvent(e.id);
}

void AddEventForm::eventLoaded(const oris::Event& event) {
    const oris::Event* selected = selectedEvent();
    if (!selected || selected->id != event.id) return;  // another event was selected meanwhile
    details_ = event;
    setField(region_, event.region);
    fillMapFields();
    updateUi();
}

void AddEventForm::fillMapFields() {
    {
        const QSignalBlocker blocker(category_);
        const QString text = category_->currentText();
        category_->clear();
        category_->addItems(details_.classes);
        category_->setEditText(text);
    }
    const QString baseName = mapSource_.isEmpty() ? QString() : QFileInfo(mapSource_).completeBaseName();
    const QString orisMap = oris::shortMapName(details_.map);
    if (const auto split = oris::splitMapFileName(baseName, details_.classes, orisMap)) {
        setField(mapName_, split->first);
        setField(category_, split->second);
    } else {
        setField(mapName_, orisMap.isEmpty() ? baseName : orisMap);
        setField(category_, QString());
    }
}

// --- Folder ------------------------------------------------------------------------------------------------------

database::EventInfo AddEventForm::info() const {
    database::EventInfo i = original_;
    i.date = date_->date();
    i.startTime = startTime_;
    i.startPosition = startPosition_;
    i.name = name_->text().trimmed();
    i.location = place_->text().trimmed();
    i.level = level_->text().trimmed();
    i.discipline = discipline_->text().trimmed();
    i.organiser = organiser_->text().trimmed();
    i.region = region_->text().trimmed();
    i.mapName = mapName_->text().trimmed();
    i.category = category_->currentText().trimmed();
    if (editing()) i.orisId = current_.id;
    else if (const oris::Event* e = selectedEvent()) i.orisId = e->id;
    return i;
}

void AddEventForm::updateUi() {
    const database::EventInfo i = info();
    const QString url = oris::eventUrl(i.orisId);
    orisLink_->setText(url.isEmpty() ? QString() : QStringLiteral("<a href=\"%1\">ORIS %2</a>").arg(url, i.orisId));
    orisLink_->setToolTip(url);
    orisLink_->setVisible(!url.isEmpty());
    if (editing() || describing()) {
        status_->setText(message_);
        create_->setEnabled(true);
        return;
    }
    const QString databaseFolder = applicationSettings_->databaseFolder();
    const bool named = !database::sanitizeFileName(i.level).isEmpty() && !database::sanitizeFileName(i.location).isEmpty();
    QString preview;
    if (named) {
        const database::FolderPlan plan = database::planFolder(databaseFolder, i);
        preview = tr("New folder: %1").arg(plan.folderName);
        if (!plan.renameFrom.isEmpty()) preview += QLatin1Char('\n') + tr("Renamed: %1 \u2192 %2").arg(plan.renameFrom, plan.renameTo);
    }
    preview_->setText(preview);
    QString status = message_;
    if (status.isEmpty()) {
        const QString existing = database::findOrisEvent(databaseFolder, i.date, i.orisId);
        if (!existing.isEmpty()) status = tr("Already in the database: %1").arg(existing);
    }
    status_->setText(status);
    create_->setEnabled(named && !mapSource_.isEmpty() && !routeSource_.isEmpty() && !database::sanitizeFileName(i.mapName).isEmpty() &&
                        !databaseFolder.isEmpty());
}

void AddEventForm::saveChanges() {
    try {
        if (editing()) {
            database::saveEvent(editFolder_, info());
        } else {
            const QString folder = describedFolder_();
            if (folder.isEmpty()) return;
            if (database::isEventFolder(folder) &&
                QMessageBox::question(this, windowTitle(), tr("The folder already has an event. Replace it?\n%1").arg(QDir::toNativeSeparators(folder)),
                                      QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
                return;
            database::writeEvent(folder, info());
        }
    } catch (const fr::Exception& e) {
        QMessageBox::critical(this, windowTitle(), e.message());
        return;
    }
    accept();
}

void AddEventForm::create() {
    if (editing() || describing()) {
        saveChanges();
        return;
    }
    try {
        createdEvent_ = database::createEvent(applicationSettings_->databaseFolder(), info(), mapSource_, routeSource_);
    } catch (const fr::Exception& e) {
        QMessageBox::critical(this, windowTitle(), e.message());
        updateUi();
        return;
    }
    if (!createdEvent_.renamedFrom.isEmpty()) {
        for (auto* list : {&applicationSettings_->recentDocumentFileNames(), &applicationSettings_->recentMapImageFileNames(),
                           &applicationSettings_->recentRouteFileNames()})
            replaceFolder(*list, createdEvent_.renamedFrom, createdEvent_.renamedTo);
    }
    accept();
}

}  // namespace fr::ui
