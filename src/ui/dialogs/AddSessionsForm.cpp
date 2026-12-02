#include "ui/dialogs/AddSessionsForm.h"

#include "core/ApplicationSettings.h"
#include "core/Document.h"
#include "core/DocumentSettings.h"
#include "core/LapCollection.h"
#include "core/Map.h"
#include "core/RouteLineSettings.h"
#include "core/Session.h"
#include "core/SessionCollection.h"
#include "core/SessionInfo.h"
#include "core/SessionPerson.h"
#include "core/SessionSettings.h"
#include "core/Strings.h"
#include "core/Transformation.h"
#include "core/importers/GPSDevice.h"
#include "core/importers/ImportResult.h"
#include "core/importers/RouteFileFormat.h"
#include "core/importers/SupportedImportFormatManager.h"
#include "ui/dialogs/CreateNewForm.h"
#include "ui/widgets/FileSelectorControl.h"

#include <QComboBox>
#include <QCompleter>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace fr::ui {

using namespace fr::importers;

namespace {
QString exceptionMessageOf(const std::exception_ptr& ep) {
    if (!ep) return QString();
    try {
        std::rethrow_exception(ep);
    } catch (const fr::Exception& e) {
        return e.message();
    } catch (const std::exception& e) {
        return QString::fromLocal8Bit(e.what());
    } catch (...) {
        return QStringLiteral("Unknown error");
    }
}
}  // namespace

AddSessionsForm::AddSessionsForm(const DocumentPtr& document, const ApplicationSettingsPtr& applicationSettings, QWidget* parent)
    : QDialog(parent), applicationSettings_(applicationSettings ? applicationSettings : std::make_shared<ApplicationSettings>()) {
    initializeComponent();
    supportedRouteFileFormats_ = SupportedImportFormatManager::getSupportedRouteFileFormats();
    for (const auto& f : supportedRouteFileFormats_) routeFileFormatComboBox_->addItem(f->toString());
    routeFileFormatComboBox_->setCurrentIndex(0);
    // FastRoute: direct GPS device reading is out of scope - routes always come from a file.
    routeFromGpsDevice_->hide();
    routeGpsDevice_->hide();
    for (auto* b : findChildren<QPushButton*>())
        if (QString(b->text()).remove('&') == tr("Refresh").remove('&')) b->hide();
    routeFromFile_->setChecked(true);
    document_ = document;
    sessions_ = document_ && document_->sessions() ? document_->sessions()->copy() : std::make_shared<SessionCollection>();
    updateSessionGrid();
    updateUI();
}

void AddSessionsForm::initializeComponent() {
    setWindowTitle(tr("Add routes"));
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);

    auto* addRouteGroup = new QGroupBox(tr("Add route"), this);
    routeFromGpsDevice_ = new QRadioButton(tr("From &GPS device:"), addRouteGroup);
    routeFromGpsDevice_->setChecked(true);
    routeGpsDevice_ = new QComboBox(addRouteGroup);
    routeGpsDevice_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    routeGpsDevice_->setMinimumContentsLength(20);
    routeFromFile_ = new QRadioButton(tr("From fil&e:"), addRouteGroup);
    routeFileName_ = new QLineEdit(addRouteGroup);
    {
        auto* model = new QFileSystemModel(routeFileName_);
        model->setRootPath(QString());
        auto* completer = new QCompleter(model, routeFileName_);
        completer->setCaseSensitivity(Qt::CaseInsensitive);
        routeFileName_->setCompleter(completer);
    }
    routeFileNameBrowse_ = new QPushButton(tr("Bro&wse..."), addRouteGroup);
    routeFileFormatLabel_ = new QLabel(tr("File for&mat:"), addRouteGroup);
    routeFileFormatComboBox_ = new QComboBox(addRouteGroup);
    routeFileFormatComboBox_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    routeFileFormatComboBox_->setMinimumContentsLength(20);
    routeFileFormatLabel_->setBuddy(routeFileFormatComboBox_);
    addSessionButton_ = new QPushButton(tr("&Add route"), addRouteGroup);
    addSessionButton_->setAutoDefault(false);

    auto* grid = new QGridLayout(addRouteGroup);
    grid->setHorizontalSpacing(6);
    grid->setColumnMinimumWidth(0, 100);
    grid->addWidget(routeFromGpsDevice_, 0, 0);
    grid->addWidget(routeGpsDevice_, 0, 1);
    grid->addWidget(routeFromFile_, 1, 0);
    grid->addWidget(routeFileName_, 1, 1);
    grid->addWidget(routeFileNameBrowse_, 1, 2);
    grid->addWidget(routeFileFormatLabel_, 2, 0);
    grid->addWidget(routeFileFormatComboBox_, 2, 1);
    grid->addWidget(addSessionButton_, 3, 1, Qt::AlignLeft);
    grid->setColumnStretch(1, 1);
    grid->setColumnMinimumWidth(2, 75);

    sessionGrid_ = new QTableWidget(0, 1, this);
    sessionGrid_->setHorizontalHeaderLabels({tr("Name")});
    sessionGrid_->horizontalHeader()->setStretchLastSection(false);
    sessionGrid_->setColumnWidth(0, 100);
    sessionGrid_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    sessionGrid_->setSelectionBehavior(QAbstractItemView::SelectRows);

    ok_ = new QPushButton(tr("OK"), this);
    ok_->setDefault(true);
    cancel_ = new QPushButton(tr("Cancel"), this);
    auto* buttons = new QHBoxLayout;
    buttons->addStretch();
    buttons->addWidget(ok_);
    buttons->addWidget(cancel_);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 12, 4, 12);
    layout->addWidget(addRouteGroup);
    layout->addWidget(sessionGrid_, 1);
    layout->addLayout(buttons);

    setTabOrder(routeFromFile_, routeFileName_);
    setTabOrder(routeFileName_, routeFileNameBrowse_);
    setTabOrder(routeFileNameBrowse_, routeFileFormatComboBox_);
    setTabOrder(routeFileFormatComboBox_, routeFromGpsDevice_);
    setTabOrder(routeFromGpsDevice_, routeGpsDevice_);
    setTabOrder(routeGpsDevice_, addSessionButton_);
    setTabOrder(addSessionButton_, ok_);
    setTabOrder(ok_, cancel_);
    setTabOrder(cancel_, sessionGrid_);

    connect(ok_, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancel_, &QPushButton::clicked, this, &QDialog::reject);
    connect(routeFileNameBrowse_, &QPushButton::clicked, this, &AddSessionsForm::routeFileNameBrowseClick);
    connect(routeFromFile_, &QRadioButton::toggled, this, [this] { updateUI(); });
    connect(routeFromGpsDevice_, &QRadioButton::toggled, this, [this] {
        if (routeFromGpsDevice_->isChecked()) searchForGPSDevices();
        updateUI();
    });
    connect(routeFileName_, &QLineEdit::textChanged, this, [this] { updateRouteFileFormat(); });
    connect(addSessionButton_, &QPushButton::clicked, this, &AddSessionsForm::import);

    setMinimumSize(738, 269);
    setMaximumWidth(738);
    resize(738, 325);
}

QString AddSessionsForm::routeFileName() const { return routeFileName_->text(); }
void AddSessionsForm::setRouteFileName(const QString& fileName) { routeFileName_->setText(fileName); }
bool AddSessionsForm::routeFromFile() const { return routeFromFile_->isChecked(); }
void AddSessionsForm::setRouteFromFile(bool fromFile) {
    if (fromFile) routeFromFile_->setChecked(true);
    else routeFromGpsDevice_->setChecked(true);
}
int AddSessionsForm::sessionGridRowCount() const { return sessionGrid_->rowCount(); }

void AddSessionsForm::routeFileNameBrowseClick() {
    QStringList netFilters;
    for (const auto& f : supportedRouteFileFormats_) netFilters << f->fileFilter();
    const QStringList qtFilters = winFormsFilterToQtFilters(netFilters.join('|'));
    QFileDialog dialog(this, Strings::SelectRouteFile());
    dialog.setFileMode(QFileDialog::ExistingFile);
    dialog.setNameFilters(qtFilters);
    const int index = routeFileFormatComboBox_->currentIndex();
    if (index >= 0 && index < qtFilters.size()) dialog.selectNameFilter(qtFilters[index]);
    const auto& folders = applicationSettings_->initialFolders();
    const auto it = folders.find(ApplicationSettings::FileDialogType::ImportRoute);
    if (it != folders.end()) dialog.setDirectory(it->second);
    if (dialog.exec() == QDialog::Accepted && !dialog.selectedFiles().isEmpty()) {
        const QString fileName = QDir::toNativeSeparators(dialog.selectedFiles().first());
        routeFileName_->setText(fileName);
        const int filterIndex = static_cast<int>(qtFilters.indexOf(dialog.selectedNameFilter()));
        if (filterIndex >= 0) routeFileFormatComboBox_->setCurrentIndex(filterIndex);
        applicationSettings_->initialFolders()[ApplicationSettings::FileDialogType::ImportRoute] =
            QDir::toNativeSeparators(QFileInfo(fileName).absolutePath());
    }
}

void AddSessionsForm::import() {
    if (routeFromFile_->isChecked() && !QFileInfo(routeFileName_->text()).isFile()) {
        QMessageBox::critical(this, Strings::InvalidRoute(), Strings::RouteFileDoesNotExist());
        return;
    }
    IRouteImporterPtr routeImporter;
    if (routeFromFile_->isChecked()) {
        const int index = routeFileFormatComboBox_->currentIndex();
        if (index < 0 || index >= static_cast<int>(supportedRouteFileFormats_.size())) return;
        IRouteFileImporterPtr importer = supportedRouteFileFormats_[static_cast<size_t>(index)]->importer();
        importer->setFileName(routeFileName_->text());
        routeImporter = importer;
    } else {
        const int index = routeGpsDevice_->currentIndex();
        if (index < 0 || index >= static_cast<int>(listedGPSDevices_.size())) {
            QMessageBox::critical(this, Strings::InvalidRoute(), Strings::NoGPSDevicesConnectedMessageBox());
            return;
        }
        routeImporter = listedGPSDevices_[static_cast<size_t>(index)]->importer();
    }
    const auto beginToken = routeImporter->beginWork.connect([this](IRouteImporter*) { setCursor(Qt::WaitCursor); });
    const auto endToken = routeImporter->endWork.connect([this](IRouteImporter*) { unsetCursor(); });
    struct Disconnect {
        IRouteImporterPtr importer;
        size_t begin, end;
        ~Disconnect() {
            importer->beginWork.disconnect(begin);
            importer->endWork.disconnect(end);
        }
    } disconnectGuard{routeImporter, beginToken, endToken};

    try {
        if (routeImporter->showPreImportDialogs() != QDialog::Accepted) return;
    } catch (const std::exception& e) {  // FastRoute: the original let this exception propagate
        unsetCursor();
        const auto* fe = dynamic_cast<const fr::Exception*>(&e);
        showExceptionMessage(this, fe ? fe->message() : QString::fromLocal8Bit(e.what()), Strings::InvalidRoute());
        return;
    }
    try {
        routeImporter->import();
    } catch (...) {
        if (!routeImporter->importResult()) routeImporter->setImportResult(std::make_shared<ImportResult>());
        const ImportResultPtr& r = routeImporter->importResult();
        r->setSucceeded(false);
        r->setError(ImportError::Unknown);
        r->setException(std::current_exception());
        r->setErrorMessage(exceptionMessageOf(std::current_exception()));
    }
    if (!routeImporter->importResult()) routeImporter->setImportResult(std::make_shared<ImportResult>());
    const ImportResultPtr result = routeImporter->importResult();
    if (!result->succeeded()) {
        switch (result->error()) {
            case ImportError::NoWaypoints: result->setErrorMessage(Strings::RouteImportError_NoWaypoints()); break;
            case ImportError::NoWaypointTimes: result->setErrorMessage(Strings::RouteImportError_NoWaypointTimes()); break;
            default: break;
        }
        unsetCursor();
        if (result->exception()) showExceptionMessage(this, exceptionMessageOf(result->exception()), Strings::InvalidRoute());
        else QMessageBox::critical(this, Strings::InvalidRoute(),
                                   result->errorMessage().isEmpty() ? Strings::RouteImportError_NoWaypoints() : result->errorMessage());
        return;
    }
    const QColor colors[5] = {QColor(Qt::red), QColor(Qt::blue), QColor(0, 100, 0) /*DarkGreen*/, QColor(255, 140, 0) /*DarkOrange*/,
                              QColor(169, 169, 169) /*DarkGray*/};
    SessionSettingsPtr sessionSettings = document_->settings()->defaultSessionSettings()->copy();
    auto& pace = sessionSettings->routeLineSettingsCollection()[WaypointAttribute::Pace];
    if (pace) {
        pace->setMonochromeColor(colorFromArgb(255, colors[sessions_->count() % 5]));  // FastRoute: fully opaque
        pace->setMonochromeWidth(3.0);
    }
    const TransformationPtr averageTransformation = document_->sessions()->calculateAverageTransformation();
    auto session = std::make_shared<Session>(result->route(), result->laps(), document_->map()->image().size(),
                                             averageTransformation ? averageTransformation->transformationMatrix() : GeneralMatrix(),
                                             document_->projectionOrigin(), sessionSettings);
    session->createAdjustedRoute();
    sessions_->add(session);
    updateSessionGrid();
}

void AddSessionsForm::updateUI() {
    routeFileName_->setEnabled(routeFromFile_->isChecked());
    routeFileNameBrowse_->setEnabled(routeFromFile_->isChecked());
    routeFileFormatComboBox_->setEnabled(routeFromFile_->isChecked());
    routeGpsDevice_->setEnabled(routeFromGpsDevice_->isChecked());
}

bool AddSessionsForm::searchForGPSDevices() {
    routeGpsDevice_->clear();
    listedGPSDevices_ = SupportedImportFormatManager::searchForGPSDevices(supportedGPSDevices_);
    const bool found = !listedGPSDevices_.empty();
    if (!found) {
        routeGpsDevice_->addItem(Strings::NoGPSDevicesConnected());
    } else {
        for (const auto& d : listedGPSDevices_) routeGpsDevice_->addItem(d->toString());
    }
    routeGpsDevice_->setCurrentIndex(0);
    return found;
}

void AddSessionsForm::updateRouteFileFormat() {
    // FastRoute: picks the specific format (case-insensitive), not the leading "All supported route files" entry.
    const RouteFileFormatPtr format = SupportedImportFormatManager::findRouteFileFormat(routeFileName_->text(), supportedRouteFileFormats_);
    if (!format) return;
    const auto it = std::find(supportedRouteFileFormats_.begin(), supportedRouteFileFormats_.end(), format);
    if (it != supportedRouteFileFormats_.end()) routeFileFormatComboBox_->setCurrentIndex(static_cast<int>(it - supportedRouteFileFormats_.begin()));
}

void AddSessionsForm::updateSessionGrid() {
    // The original bound the column to a non-existing Session.Name property (always empty);
    // FastRoute shows the session's person.
    sessionGrid_->setRowCount(sessions_->count());
    for (int i = 0; i < sessions_->count(); i++) {
        const SessionPtr& s = (*sessions_)[i];
        QString name;
        if (s && s->sessionInfo() && s->sessionInfo()->person()) name = s->sessionInfo()->person()->toString();
        sessionGrid_->setItem(i, 0, new QTableWidgetItem(name));
    }
}

}  // namespace fr::ui
