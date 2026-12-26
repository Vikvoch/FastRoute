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

#include <QAbstractItemView>
#include <QCheckBox>
#include <QCollator>
#include <QComboBox>
#include <QCompleter>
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
#include <QRegularExpressionValidator>
#include <QSignalBlocker>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <variant>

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

// The codes can be typed; the list shows them with their names.
void fillCodes(QComboBox* combo, const std::vector<std::pair<QString, QString>>& codes) {
    for (const auto& [code, name] : codes) combo->addItem(code + QStringLiteral("  ") + name, code);
    combo->setCurrentIndex(-1);
    combo->setCompleter(nullptr);
    QObject::connect(combo, &QComboBox::activated, combo, [combo](int i) { combo->setEditText(combo->itemData(i).toString()); });
}

std::optional<double> number(const QLineEdit* e) {
    bool ok = false;
    const double v = e->text().trimmed().replace(QLatin1Char(','), QLatin1Char('.')).toDouble(&ok);
    return ok ? std::optional<double>(v) : std::nullopt;
}

std::optional<int> integer(const QLineEdit* e) {
    bool ok = false;
    const int v = e->text().trimmed().toInt(&ok);
    return ok ? std::optional<int>(v) : std::nullopt;
}

QString numberText(const std::optional<double>& v) { return v ? QString::number(*v) : QString(); }
QString numberText(const std::optional<int>& v) { return v ? QString::number(*v) : QString(); }
QString timeText(const std::optional<int>& v) { return v ? database::durationText(*v) : QString(); }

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
    dropLabel_ = new QLabel(tr("Drop the map images and a route file here"), drop);
    dropLabel_->setAlignment(Qt::AlignCenter);
    files->addWidget(dropLabel_, 0, 0, 1, 4);
    mapFile_ = readOnlyEdit("mapFile");
    routeFile_ = readOnlyEdit("routeFile");
    browseMap_ = new QPushButton(tr("Browse..."), drop);
    browseRoute_ = new QPushButton(tr("Browse..."), drop);
    files->addWidget(new QLabel(tr("Map"), drop), 1, 0);
    files->addWidget(mapFile_, 1, 1);
    browseMap_->setObjectName("browseMap");
    browseRoute_->setObjectName("browseRoute");
    files->addWidget(browseMap_, 1, 2);
    files->addWidget(new QLabel(tr("Route"), drop), 2, 0);
    files->addWidget(routeFile_, 2, 1);
    files->addWidget(browseRoute_, 2, 2);
    linkMaps_ = new QPushButton(tr("Link maps..."), drop);
    linkMaps_->setObjectName("linkMaps");
    linkMaps_->setAutoDefault(false);
    linkMaps_->hide();
    files->addWidget(linkMaps_, 1, 3);
    mapList_ = new QWidget(drop);
    mapList_->hide();
    files->addWidget(mapList_, 3, 0, 1, 4);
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
    refresh_ = new QPushButton(tr("Refresh"), matchRow);
    refresh_->setObjectName("refresh");
    refresh_->setToolTip(tr("Loads the course and the result from ORIS again"));
    matchLayout->addWidget(refresh_);
    date_ = new QDateEdit(QDate::currentDate(), this);
    date_->setObjectName("date");
    date_->setCalendarPopup(true);
    date_->setKeyboardTracking(false);
    name_ = edit("name");
    place_ = edit("place");
    organiser_ = edit("organiser");
    region_ = edit("region");
    mapName_ = edit("mapName");
    const auto editableCombo = [this](const char* objectName) {
        auto* c = new QComboBox(this);
        c->setObjectName(QLatin1String(objectName));
        c->setEditable(true);
        c->setInsertPolicy(QComboBox::NoInsert);
        c->setAcceptDrops(false);
        c->lineEdit()->setAcceptDrops(false);
        c->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        return c;
    };
    category_ = editableCombo("category");
    level_ = editableCombo("level");
    discipline_ = editableCombo("discipline");
    fillCodes(level_, oris::levels());
    fillCodes(discipline_, oris::disciplines());
    for (QComboBox* c : {level_, discipline_}) c->view()->setMinimumWidth(220);
    type_ = new QComboBox(this);
    type_->setObjectName("type");
    type_->addItems({tr("Race"), tr("Training")});
    night_ = new QCheckBox(tr("Night"), this);
    night_->setObjectName("night");
    sport_ = new QComboBox(this);
    sport_->setObjectName("sport");
    sport_->addItems({"OB", "MTBO", "LOB", "TRAIL"});

    // Several short values in one row, each followed by its unit.
    const auto shortEdit = [&edit](const char* objectName, const char* pattern, int width) {
        QLineEdit* e = edit(objectName);
        e->setValidator(new QRegularExpressionValidator(QRegularExpression(QLatin1String(pattern)), e));
        e->setFixedWidth(width);
        return e;
    };
    constexpr const char* kInteger = "\\d{0,6}";
    constexpr const char* kDecimal = "\\d{0,5}(?:[.,]\\d{0,3})?";
    constexpr const char* kTime = "[\\d:]{0,9}";
    mapScale_ = shortEdit("mapScale", kInteger, 60);
    contourInterval_ = shortEdit("contourInterval", kDecimal, 44);
    courseLength_ = shortEdit("courseLength", kDecimal, 60);
    courseClimb_ = shortEdit("courseClimb", kDecimal, 60);
    courseControls_ = shortEdit("courseControls", kInteger, 44);
    resultPlace_ = shortEdit("resultPlace", kInteger, 60);
    resultStarters_ = shortEdit("resultStarters", kInteger, 60);
    resultTime_ = shortEdit("resultTime", kTime, 60);
    resultLoss_ = shortEdit("resultLoss", kTime, 60);
    resultStatus_ = edit("resultStatus");
    resultStatus_->setMaxLength(40);
    resultStatus_->setMinimumWidth(50);
    resultsUrl_ = edit("resultsUrl");
    resultsUrl_->setPlaceholderText(QStringLiteral("https://"));
    resultsLink_ = new QLabel(this);
    resultsLink_->setObjectName("resultsLink");
    resultsLink_->setTextFormat(Qt::RichText);
    resultsLink_->setOpenExternalLinks(true);
    const auto row = [this](const std::vector<std::variant<QWidget*, QString>>& items) {
        auto* w = new QWidget(this);
        auto* l = new QHBoxLayout(w);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(6);
        for (const auto& item : items) {
            if (const auto* field = std::get_if<QWidget*>(&item)) l->addWidget(*field);
            else l->addWidget(new QLabel(std::get<QString>(item), w));
        }
        return w;
    };
    const auto withStretch = [](QWidget* w) {
        static_cast<QHBoxLayout*>(w->layout())->addStretch(1);
        return w;
    };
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
    addField(7, 0, tr("Type"), row({type_, night_}));
    addField(7, 2, tr("Sport"), sport_);
    addField(8, 0, tr("Map name"), mapName_, 3);
    addField(9, 0, tr("Map scale"), withStretch(row({QStringLiteral("1:"), mapScale_, tr("contour interval"), contourInterval_, QStringLiteral("m")})), 3);
    addField(10, 0, tr("Course"),
             withStretch(row({courseLength_, QStringLiteral("km"), courseClimb_, tr("m climb"), courseControls_, tr("controls")})), 3);
    addField(11, 0, tr("Result"),
             row({resultPlace_, tr("of", "place 7 of 31"), resultStarters_, tr("Time"), resultTime_, QStringLiteral("+"), resultLoss_, tr("Status"), resultStatus_}), 3);
    addField(12, 0, tr("Results link"), row({resultsUrl_, resultsLink_}), 3);
    grid->setColumnStretch(1, 1);
    grid->setColumnStretch(3, 1);
    layout->addLayout(grid);

    // --- Folder
    auto* folderRow = new QHBoxLayout();
    folderRow->setSpacing(8);
    databaseFolder_ = readOnlyEdit("databaseFolder");
    databaseFolder_->setText(QDir::toNativeSeparators(applicationSettings_->databaseFolder()));
    auto* browseDatabase = new QPushButton(tr("Browse..."), this);
    databaseLabel_ = new QLabel(tr("Database folder"), this);
    folderRow->addWidget(databaseLabel_);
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
    for (QPushButton* b : {browseMap_, browseRoute_, browseDatabase, refresh_}) b->setAutoDefault(false);
    addOnly_ = {dropLabel_, browseMap_, browseRoute_, databaseLabel_, databaseFolder_, browseDatabase, preview_};

    connect(browseMap_, &QPushButton::clicked, this, &AddEventForm::browseMap);
    connect(browseRoute_, &QPushButton::clicked, this, &AddEventForm::browseRoute);
    connect(linkMaps_, &QPushButton::clicked, this, &AddEventForm::browseMapsToLink);
    connect(browseDatabase, &QPushButton::clicked, this, [this] {
        if (!chooseDatabaseFolder(applicationSettings_, this)) return;
        databaseFolder_->setText(QDir::toNativeSeparators(applicationSettings_->databaseFolder()));
        updateUi();
    });
    connect(buttons, &QDialogButtonBox::accepted, this, &AddEventForm::create);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(date_, &QDateEdit::dateChanged, this, [this] {
        edited_.insert(date_);
        search();
    });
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
        for (QWidget* w : std::initializer_list<QWidget*>{name_, place_, level_, discipline_, organiser_, region_, type_, night_, sport_, mapScale_,
                                                          contourInterval_, courseLength_, resultPlace_, resultsUrl_})
            edited_.remove(w);
        applySelectedEvent();
    });
    for (QLineEdit* e : {name_, place_, organiser_, region_, mapName_, mapScale_, contourInterval_}) {
        connect(e, &QLineEdit::textEdited, this, [this, e] { edited_.insert(e); });
        connect(e, &QLineEdit::textChanged, this, [this] { updateUi(); });
    }
    for (QComboBox* c : {category_, level_, discipline_}) {
        connect(c->lineEdit(), &QLineEdit::textEdited, this, [this, c] { edited_.insert(c); });
        connect(c, &QComboBox::activated, this, [this, c] { edited_.insert(c); });
        connect(c, &QComboBox::currentTextChanged, this, [this] { updateUi(); });
    }
    for (QComboBox* c : {level_, discipline_})
        connect(c, &QComboBox::currentTextChanged, this, [this] { setType(level_->currentText(), discipline_->currentText()); });
    for (QComboBox* c : {type_, sport_}) connect(c, &QComboBox::activated, this, [this, c] { edited_.insert(c); });
    connect(night_, &QCheckBox::clicked, this, [this] { edited_.insert(night_); });
    // The course and the result are each kept or replaced as a whole.
    for (QLineEdit* e : {courseLength_, courseClimb_, courseControls_}) connect(e, &QLineEdit::textEdited, this, [this] { edited_.insert(courseLength_); });
    for (QLineEdit* e : {resultPlace_, resultStarters_, resultTime_, resultLoss_, resultStatus_})
        connect(e, &QLineEdit::textEdited, this, [this] { edited_.insert(resultPlace_); });
    connect(resultsUrl_, &QLineEdit::textEdited, this, [this] { edited_.insert(resultsUrl_); });
    connect(resultsUrl_, &QLineEdit::textChanged, this, [this] { updateUi(); });
    connect(category_, &QComboBox::currentTextChanged, this, &AddEventForm::fillCourse);
    connect(category_, &QComboBox::currentTextChanged, this, &AddEventForm::fillResultsUrl);
    connect(refresh_, &QPushButton::clicked, this, &AddEventForm::refresh);
    connect(oris_, &OrisClient::eventsFound, this, &AddEventForm::eventsFound);
    connect(oris_, &OrisClient::eventLoaded, this, &AddEventForm::eventLoaded);
    connect(oris_, &OrisClient::resultLoaded, this, &AddEventForm::resultLoaded);
    connect(oris_, &OrisClient::loadFailed, this, [this] {
        if (!refreshing_) return;
        refreshing_ = false;
        message_ = tr("ORIS could not be reached.");
        updateUi();
    });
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
    if (changeMap_) browseMap_->show();
    if (changeRoute_) browseRoute_->show();
    linkMaps_->show();
    showMaps();
    mapFile_->setText(original_.mapFile);
    for (const database::EventMap& m : original_.maps)
        if (openDocument_ && !m.mapFile.isEmpty() && m.document.compare(openDocument_(), Qt::CaseInsensitive) == 0) mapFile_->setText(m.mapFile);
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
    showFolder(folder);
    current_.id = original_.orisId;
    current_.parentId = original_.parentOrisId;
    current_.sport = original_.sport;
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
    type_->setCurrentIndex(original_.training ? 1 : 0);
    night_->setChecked(original_.night);
    setField(sport_, original_.sport);
    setField(mapScale_, numberText(original_.mapScale));
    setField(contourInterval_, numberText(original_.contourInterval));
    courseLength_->setText(numberText(original_.course.lengthKm));
    courseClimb_->setText(numberText(original_.course.climbM));
    courseControls_->setText(numberText(original_.course.controls));
    fillResult(original_.result);
    resultsUrl_->setText(original_.resultsUrl);
    // Nothing is replaced unless another event is chosen; only missing values are filled in.
    for (QWidget* w : std::initializer_list<QWidget*>{name_, place_, level_, discipline_, organiser_, mapName_, category_, type_, night_, sport_})
        edited_.insert(w);
    for (QLineEdit* e : {region_, mapScale_, contourInterval_})
        if (!e->text().isEmpty()) edited_.insert(e);
    if (!original_.course.isEmpty()) edited_.insert(courseLength_);
    if (!original_.result.isEmpty()) edited_.insert(resultPlace_);
    // A link to the splits in ORIS follows the category.
    if (!original_.resultsUrl.isEmpty() && !oris::isSplitsUrl(original_.resultsUrl)) edited_.insert(resultsUrl_);
    eventsFound({}, -1);
    search();
    adjustSize();
    return true;
}

// --- Maps of an existing event --------------------------------------------------------------------------------------

void AddEventForm::setOpenDocument(const std::function<QString()>& document, const std::function<void(const QString&)>& openMap) {
    openDocument_ = document;
    openMap_ = openMap;
}

void AddEventForm::setChangeFiles(const std::function<bool(const QString&)>& changeMap,
                                  const std::function<bool(const QString&, const importers::ImportResultPtr&)>& changeRoute) {
    changeMap_ = changeMap;
    changeRoute_ = changeRoute;
}

void AddEventForm::showFiles(const QString& mapFile, const QString& routeFile) {
    if (!mapFile.isEmpty()) mapFile_->setText(mapFile);
    if (!routeFile.isEmpty()) routeFile_->setText(routeFile);
}

void AddEventForm::showFolder(const QString& folder) {
    databaseLabel_->setText(tr("Folder"));
    databaseFolder_->setText(QDir::toNativeSeparators(folder));
    databaseLabel_->show();
    databaseFolder_->show();
}

void AddEventForm::linkMaps(const QStringList& fileNames) {
    for (const QString& f : fileNames)
        if (!mapsToLink_.contains(f, Qt::CaseInsensitive)) mapsToLink_ << f;
    showMaps();
}

void AddEventForm::browseMapsToLink() {
    const QString images = io::mapImageFileDialogFilter();
    const QString extensions = images.section(QStringLiteral(";;"), 0, 0).section(QLatin1Char('('), 1).section(QLatin1Char(')'), 0, 0);
    const QString filter = QStringLiteral("%1 (%2 *.qrt);;").arg(tr("Map images and documents"), extensions) + images;
    linkMaps(QFileDialog::getOpenFileNames(this, tr("Link maps..."), editFolder_, filter));
}

void AddEventForm::showMaps() {
    std::vector<database::EventMap> maps = original_.maps;
    if (editing()) {
        try {
            maps = database::readEvent(editFolder_).maps;
        } catch (const fr::Exception&) {  // reported on Save
        }
    }
    auto* list = new QWidget(mapList_->parentWidget());
    auto* grid = new QGridLayout(list);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(8);
    grid->setVerticalSpacing(4);
    grid->setColumnStretch(1, 1);
    int row = 0;
    const auto button = [&](const QString& text, const QString& objectName, int column, const std::function<void()>& clicked) {
        auto* b = new QPushButton(text, list);
        b->setObjectName(objectName);
        b->setAutoDefault(false);
        connect(b, &QPushButton::clicked, this, clicked);
        grid->addWidget(b, row, column);
    };
    const auto addRow = [&](const QString& name) {
        grid->addWidget(new QLabel(tr("Map %1").arg(row + 1), list), row, 0);
        auto* label = new QLabel(name, list);
        label->setTextFormat(Qt::PlainText);
        grid->addWidget(label, row, 1);
    };
    if (maps.empty() && !mapsToLink_.isEmpty()) {
        addRow(original_.mapFile.isEmpty() && openDocument_ ? openDocument_() : original_.mapFile);
        row++;
    }
    for (size_t i = 0; i < maps.size(); i++) {
        const QString document = maps[i].document;
        if (mapsToRemove_.contains(document)) continue;
        addRow(document);
        const QString path = QDir(editFolder_).filePath(document);
        if (!QFileInfo(path).isFile()) grid->addWidget(new QLabel(tr("not saved yet"), list), row, 2);
        if (openMap_ && document.compare(openDocument_(), Qt::CaseInsensitive) != 0)
            button(tr("Open"), QStringLiteral("open%1").arg(row + 1), 3, [this, path] { openMap_(path); });
        if (i > 0)
            button(tr("Remove"), QStringLiteral("remove%1").arg(row + 1), 4, [this, document] {
                mapsToRemove_ << document;
                showMaps();
            });
        row++;
    }
    for (const QString& f : mapsToLink_) {
        addRow(QFileInfo(f).fileName());
        button(tr("Remove"), QStringLiteral("remove%1").arg(row + 1), 4, [this, f] {
            mapsToLink_.removeOne(f);
            showMaps();
        });
        row++;
    }
    delete mapList_->parentWidget()->layout()->replaceWidget(mapList_, list);
    mapList_->hide();
    mapList_->setParent(nullptr);
    mapList_->deleteLater();  // may contain the button that was clicked
    mapList_ = list;
    mapList_->setVisible(row > 1);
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
    QStringList maps;
    QString route;
    std::vector<QString> either;  // KMZ and QuickRoute JPEG files can be both
    for (const QString& f : fileNames) {
        const bool isFile = QFileInfo(f).isFile();
        const bool asMap = isFile && isMapFile(f), asRoute = isFile && isRouteFile(f);
        if (asMap && asRoute) either.push_back(f);
        else if (asMap) maps << f;
        else if (asRoute) route = f;
        else unsupported << (isFile ? QFileInfo(f).fileName() : f);
    }
    for (const QString& f : either) {
        if (maps.isEmpty() || !route.isEmpty()) maps << f;
        else route = f;
    }
    if (!maps.isEmpty()) setMapFiles(maps);
    if (!route.isEmpty()) setRouteFile(route);
    if (!unsupported.isEmpty()) {
        message_ = tr("Not a map image or route file: %1").arg(unsupported.join(QStringLiteral(", ")));
        updateUi();
    }
}

QString AddEventForm::startFolder(const QString& fileName, int fileDialogType) const {
    if (QFileInfo(fileName).isAbsolute()) return QFileInfo(fileName).absolutePath();
    const auto& folders = applicationSettings_->initialFolders();
    const auto it = folders.find(static_cast<ApplicationSettings::FileDialogType>(fileDialogType));
    return it == folders.end() ? QString() : it->second;
}

void AddEventForm::browseMap() {
    const auto type = ApplicationSettings::FileDialogType::ImportMapImage;
    const QString folder = startFolder(mapSource_, static_cast<int>(type)), filter = io::mapImageFileDialogFilter();
    QStringList files;
    if (editing() || describing()) files << QFileDialog::getOpenFileName(this, tr("Map image"), folder, filter);
    else files = QFileDialog::getOpenFileNames(this, tr("Map image"), folder, filter);
    files.removeAll(QString());
    if (files.isEmpty()) return;
    applicationSettings_->initialFolders()[type] = QFileInfo(files.first()).absolutePath();
    setMapFiles(files);
}

void AddEventForm::browseRoute() {
    QStringList filters;
    for (const auto& format : importers::SupportedImportFormatManager::getSupportedRouteFileFormats()) filters << format->fileFilter();
    const auto type = ApplicationSettings::FileDialogType::ImportRoute;
    const QString f = QFileDialog::getOpenFileName(this, tr("Route"), startFolder(routeSource_.isEmpty() ? mapSource_ : routeSource_, static_cast<int>(type)),
                                                   winFormsFilterToQtFilters(filters.join(QLatin1Char('|'))).join(QStringLiteral(";;")));
    if (f.isEmpty()) return;
    applicationSettings_->initialFolders()[type] = QFileInfo(f).absolutePath();
    setRouteFile(f);
}

void AddEventForm::setMapFiles(QStringList fileNames) {
    // Explorer lists the file that was grabbed first. "map 2" comes before "map 10".
    QCollator byName;
    byName.setNumericMode(true);
    std::sort(fileNames.begin(), fileNames.end(), [&](const QString& a, const QString& b) {
        return byName.compare(QFileInfo(a).completeBaseName(), QFileInfo(b).completeBaseName()) < 0;
    });
    mapSource_ = fileNames.takeFirst();
    mapChosen_ = true;
    moreMaps_ = fileNames;
    QString text = QDir::toNativeSeparators(mapSource_);
    if (!moreMaps_.isEmpty()) text = QFileInfo(mapSource_).fileName();
    for (const QString& f : moreMaps_) text += QStringLiteral(", ") + QFileInfo(f).fileName();
    mapFile_->setText(text);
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
    if (auto* combo = qobject_cast<QComboBox*>(field)) {
        if (combo->isEditable()) combo->setEditText(text);
        else {
            if (combo->findText(text) < 0) combo->addItem(text);
            combo->setCurrentText(text);
        }
    }
    else if (auto* e = qobject_cast<QLineEdit*>(field)) {
        e->setText(text);
        e->setCursorPosition(0);
    }
}

void AddEventForm::applySelectedEvent() {
    refreshing_ = false;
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
    setField(sport_, e.sport.isEmpty() ? QStringLiteral("OB") : e.sport);
    fillMapFields();
    if (!edited_.contains(resultPlace_)) fillResult({});
    updateUi();
    if (selected) oris_->loadEvent(e.id);
}

void AddEventForm::setType(const QString& level, const QString& discipline) {
    if (!edited_.contains(type_)) type_->setCurrentIndex(oris::isTraining(level.trimmed(), discipline.trimmed()) ? 1 : 0);
    if (!edited_.contains(night_)) night_->setChecked(oris::isNight(discipline.trimmed()));
}

void AddEventForm::eventLoaded(const oris::Event& event) {
    const oris::Event* selected = selectedEvent();
    if (!selected || selected->id != event.id) return;  // another event was selected meanwhile
    details_ = event;
    if (editing()) current_.parentId = event.parentId;
    setField(region_, event.region);
    setField(sport_, event.sport.isEmpty() ? QStringLiteral("OB") : event.sport);
    fillMapFields();
    updateUi();
    loadResult();
}

void AddEventForm::loadResult() {
    const bool refreshing = refreshing_;
    if (applicationSettings_->orisRegistration().isEmpty() || edited_.contains(resultPlace_) || date_->date() > QDate::currentDate()) {
        refreshing_ = false;
        if (refreshing)
            message_ = applicationSettings_->orisRegistration().isEmpty() ? tr("Enter your registration number in the settings to load your result.") : QString();
        updateUi();
        return;
    }
    oris_->loadResult(details_.id, applicationSettings_->orisRegistration(), category_->currentText().trimmed());
}

void AddEventForm::resultLoaded(const QString& eventId, const std::optional<oris::RunnerResult>& result) {
    if (details_.id != eventId) return;
    if (refreshing_) message_ = result ? QString() : tr("You are not in the results of this event in ORIS.");
    refreshing_ = false;
    if (!result) {
        updateUi();
        return;
    }
    if (!edited_.contains(resultPlace_)) fillResult(result->result);
    if (category_->currentText().trimmed().isEmpty()) setField(category_, result->className);
    updateUi();
}

void AddEventForm::refresh() {
    const oris::Event* selected = selectedEvent();
    if (!selected) return;
    const QString id = selected->id;
    edited_.remove(courseLength_);
    edited_.remove(resultPlace_);
    refreshing_ = true;
    message_ = tr("Searching ORIS...");
    updateUi();
    oris_->forget(id);
    oris_->loadEvent(id);
}

void AddEventForm::fillCourse() {
    // Without details of the class what is there stays.
    const QString className = category_->currentText().trimmed();
    if (edited_.contains(courseLength_) || (!details_.courses.contains(className) && editing() && current_.id == original_.orisId)) return;
    const database::Course c = details_.courses.value(className);
    courseLength_->setText(numberText(c.lengthKm));
    courseClimb_->setText(numberText(c.climbM));
    courseControls_->setText(numberText(c.controls));
}

void AddEventForm::fillResultsUrl() {
    const QString className = category_->currentText().trimmed();
    const QString url = date_->date() > QDate::currentDate() ? QString() : oris::splitsUrl(details_.id, details_.classIds.value(className));
    // What is in the file stays while the event is not loaded or if ORIS does not know its class.
    if (url.isEmpty() && editing() && current_.id == original_.orisId && (details_.id.isEmpty() || className == original_.category)) return;
    setField(resultsUrl_, url);
}

void AddEventForm::fillResult(const database::Result& r) {
    resultPlace_->setText(numberText(r.place));
    resultStarters_->setText(numberText(r.starters));
    resultTime_->setText(timeText(r.timeS));
    resultLoss_->setText(timeText(r.lossS));
    resultStatus_->setText(r.status);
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
    setField(mapScale_, numberText(oris::mapScale(details_.map)));
    setField(contourInterval_, numberText(oris::contourInterval(details_.map)));
    fillCourse();
    fillResultsUrl();
}

// --- Folder ------------------------------------------------------------------------------------------------------

database::EventInfo AddEventForm::info() const {
    database::EventInfo i = original_;
    i.date = date_->date();
    i.startTime = startTime_;
    i.startPosition = startPosition_;
    i.name = name_->text().trimmed();
    i.location = place_->text().trimmed();
    i.level = level_->currentText().trimmed();
    i.discipline = discipline_->currentText().trimmed();
    i.organiser = organiser_->text().trimmed();
    i.region = region_->text().trimmed();
    i.mapName = mapName_->text().trimmed();
    i.category = category_->currentText().trimmed();
    if (editing()) {
        i.orisId = current_.id;
        i.parentOrisId = current_.parentId;
    } else if (const oris::Event* e = selectedEvent()) {
        i.orisId = e->id;
        i.parentOrisId = e->parentId;
    }
    i.training = type_->currentIndex() == 1;
    i.night = night_->isChecked();
    i.sport = sport_->currentText();
    i.course = {number(courseLength_), number(courseClimb_), integer(courseControls_)};
    i.result = {integer(resultPlace_), integer(resultStarters_), database::parseDuration(resultTime_->text()),
                database::parseDuration(resultLoss_->text()), resultStatus_->text().trimmed()};
    if (i.mapScale = integer(mapScale_); i.mapScale == 0) i.mapScale.reset();
    if (i.contourInterval = number(contourInterval_); i.contourInterval == 0.0) i.contourInterval.reset();
    const QString link = resultsUrl_->text().trimmed();
    i.resultsUrl = link.isEmpty() ? QString() : QUrl::fromUserInput(link).toString();  // adds a missing http://
    return i;
}

void AddEventForm::updateUi() {
    const database::EventInfo i = info();
    const QString url = oris::eventUrl(i.orisId);
    orisLink_->setText(url.isEmpty() ? QString() : QStringLiteral("<a href=\"%1\">ORIS %2</a>").arg(url, i.orisId));
    orisLink_->setToolTip(url);
    orisLink_->setVisible(!url.isEmpty());
    refresh_->setVisible(selectedEvent() != nullptr);
    const QUrl results(i.resultsUrl, QUrl::StrictMode);
    const bool linked = results.isValid() && results.scheme().startsWith(QLatin1String("http"));
    resultsLink_->setText(linked ? QStringLiteral("<a href=\"%1\">%2</a>").arg(results.toString(QUrl::FullyEncoded).toHtmlEscaped(), tr("Open").toHtmlEscaped()) : QString());
    resultsLink_->setVisible(linked);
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

bool AddEventForm::hasDetails() const {
    const database::EventInfo i = info();
    for (const QString& s : {i.orisId, i.name, i.location, i.level, i.discipline, i.organiser, i.region, i.resultsUrl})
        if (!s.isEmpty()) return true;
    // These have a value from the start: the map's file name and the start of the route.
    if ((edited_.contains(mapName_) && !i.mapName.isEmpty()) || (edited_.contains(category_) && !i.category.isEmpty()) || edited_.contains(date_)) return true;
    return i.training || i.night || i.sport != database::EventInfo().sport || !i.course.isEmpty() || !i.result.isEmpty() || i.mapScale || i.contourInterval ||
           !mapsToLink_.isEmpty();
}

bool AddEventForm::changeFiles() {
    if (changeMap_ && mapChosen_) {
        if (!changeMap_(mapSource_)) return false;
        mapChosen_ = false;
        original_.mapFile = QFileInfo(mapSource_).fileName();
    }
    if (changeRoute_ && importedRoute_) {
        if (!changeRoute_(routeSource_, importedRoute_)) return false;
        importedRoute_.reset();
        original_.routeFile = QFileInfo(routeSource_).fileName();
    }
    return true;
}

void AddEventForm::saveChanges() {
    if (!changeFiles()) return;
    if (describing() && !editing() && !hasDetails()) {
        accept();
        return;
    }
    try {
        if (editing()) {
            // The files have been changed above, and the maps may have been in another window.
            const database::EventInfo saved = database::readEvent(editFolder_);
            database::EventInfo edited = info();
            edited.maps = saved.maps;
            edited.mapFile = saved.mapFile;
            edited.routeFile = saved.routeFile;
            edited.startTime = saved.startTime;
            edited.startPosition = saved.startPosition;
            database::saveEvent(editFolder_, edited);
        } else {
            const QString folder = describedFolder_();
            if (folder.isEmpty()) return;
            if (database::isEventFolder(folder) &&
                QMessageBox::question(this, windowTitle(), tr("The folder already has an event. Replace it?\n%1").arg(QDir::toNativeSeparators(folder)),
                                      QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
                return;
            database::writeEvent(folder, info());
            // From now on the event exists, should linking a map fail.
            if (const oris::Event* e = selectedEvent()) current_ = *e;
            original_ = database::readEvent(folder);
            editFolder_ = folder;
        }
        saveMaps(editFolder_);
    } catch (const fr::Exception& e) {
        QMessageBox::critical(this, windowTitle(), e.message());
        showMaps();
        return;
    }
    accept();
}

void AddEventForm::saveMaps(const QString& folder) {
    for (const QString& document : mapsToRemove_) {
        const std::vector<database::EventMap> maps = database::readEvent(folder).maps;
        const auto it = std::find_if(maps.begin(), maps.end(), [&](const database::EventMap& m) { return m.document == document; });
        if (it != maps.end()) database::removeMap(folder, static_cast<int>(it - maps.begin()));
    }
    mapsToRemove_.clear();
    while (!mapsToLink_.isEmpty()) {
        QString first = database::firstDocument(folder);
        if (first.isEmpty() && openDocument_) first = openDocument_();
        const database::EventMap map = database::addMap(folder, first, mapsToLink_.first());
        mapsToLink_.removeFirst();
        if (!map.mapFile.isEmpty()) addedMaps_ << map.document;
    }
}

void AddEventForm::create() {
    if (editing() || describing()) {
        saveChanges();
        return;
    }
    try {
        createdEvent_ = database::createEvent(applicationSettings_->databaseFolder(), info(), mapSource_, routeSource_, moreMaps_);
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
