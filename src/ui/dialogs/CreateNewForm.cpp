#include "ui/dialogs/CreateNewForm.h"

#include "core/ApplicationSettings.h"
#include "core/Document.h"
#include "core/DocumentSettings.h"
#include "core/KmzDocument.h"
#include "core/LapCollection.h"
#include "core/Map.h"
#include "core/Session.h"
#include "core/SessionCollection.h"
#include "core/SessionInfo.h"
#include "core/SessionPerson.h"
#include "core/Strings.h"
#include "core/Transformation.h"
#include "core/importers/FileFormat.h"
#include "core/importers/GPSDevice.h"
#include "core/importers/ImportResult.h"
#include "core/importers/RouteFileFormat.h"
#include "core/importers/SupportedImportFormatManager.h"
#include "io/DocumentIO.h"
#include "io/ImageLoader.h"
#include "io/JpegSegments.h"
#include "ui/dialogs/ImageManipulator.h"
#include "ui/dialogs/RefreshDevicesProgressIndicator.h"
#include "ui/widgets/DragDropManager.h"
#include "ui/widgets/FileSelectorControl.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QComboBox>
#include <QCompleter>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpression>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTemporaryFile>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace fr::ui {

using namespace fr::importers;

void showExceptionMessage(QWidget* parent, const QString& exceptionMessage, const QString& title) {
    QMessageBox::critical(parent, title, exceptionMessage.isEmpty() ? Strings::RouteImportError_NoWaypoints() : exceptionMessage);
}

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

QString fileFiltersJoined(const std::vector<QString>& filters) {
    QStringList list;
    for (const QString& f : filters) list << f;
    return list.join('|');
}

// Configures an editable combo box like a WinForms ComboBox with AutoCompleteSource.FileSystem.
void setupFileSystemCompleter(QComboBox* combo) {
    auto* model = new QFileSystemModel(combo);
    model->setRootPath(QString());
    auto* completer = new QCompleter(model, combo);
    completer->setCaseSensitivity(Qt::CaseInsensitive);
    combo->setCompleter(completer);
}

}  // namespace

CreateNewForm::CreateNewForm(const QString& initialRouteFileName, const ApplicationSettingsPtr& applicationSettings, QWidget* parent)
    : QDialog(parent), applicationSettings_(applicationSettings ? applicationSettings : std::make_shared<ApplicationSettings>()) {
    initializeComponent();

    for (const QString& f : applicationSettings_->recentMapImageFileNames()) mapImageFileName_->addItem(f);
    for (const QString& f : applicationSettings_->recentRouteFileNames()) routeFileName_->addItem(f);
    mapImageFileName_->setCurrentIndex(-1);
    mapImageFileName_->setEditText(QString());
    routeFileName_->setCurrentIndex(-1);
    routeFileName_->setEditText(QString());

    // FastRoute: the image file format lists every format fr::io::loadImage understands (HEIC, WebP, PDF...).
    supportedMapImageFileFormats_ = SupportedImportFormatManager::getSupportedMapFileFormats();
    if (!supportedMapImageFileFormats_.empty()) {
        QString description = Strings::FileFilter_ImageFiles().section('|', 0, 0);
        const int paren = description.indexOf('(');
        if (paren > 0) description = description.left(paren).trimmed();
        QStringList shown, patterns;
        for (const QString& e : io::supportedMapImageExtensions(false)) {
            shown << "*." + e;
            patterns << "*." + e;
        }
        supportedMapImageFileFormats_[0] =
            std::make_shared<FileFormat>(description + " (" + shown.join("; ") + ")|" + patterns.join(';'));
    }
    {
        const QSignalBlocker b(mapImageFileFormatComboBox_);
        for (const auto& f : supportedMapImageFileFormats_) mapImageFileFormatComboBox_->addItem(f->toString());
        mapImageFileFormatComboBox_->setCurrentIndex(0);
    }
    supportedRouteFileFormats_ = SupportedImportFormatManager::getSupportedRouteFileFormats();
    {
        const QSignalBlocker b(routeFileFormatComboBox_);
        for (const auto& f : supportedRouteFileFormats_) routeFileFormatComboBox_->addItem(f->toString());
        routeFileFormatComboBox_->setCurrentIndex(0);
    }
    // FastRoute: direct GPS device reading is out of scope - routes always come from a file.
    routeFromGpsDevice_->hide();
    routeGpsDevice_->hide();
    refreshButton_->hide();
    routeFromFile_->setChecked(true);
    if (!initialRouteFileName.isNull()) routeFileName_->setEditText(initialRouteFileName);
    initialTransformation_ = std::make_shared<Transformation>();
    updateUI();
    updateImageSizeLabel();
}

CreateNewForm::~CreateNewForm() {
    if (imageLoader_) imageLoader_->dispose();
    if (!tempMapFileName_.isEmpty()) QFile::remove(tempMapFileName_);
}

void CreateNewForm::initializeComponent() {
    setWindowTitle(tr("New document"));
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);

    // --- Map image ---
    mapImageGroup_ = new QGroupBox(tr("Map image"), this);
    mapImageFromFile_ = new QLabel(tr("From &file:"), mapImageGroup_);
    mapImageFileName_ = new QComboBox(mapImageGroup_);
    mapImageFileName_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    mapImageFileName_->setMinimumContentsLength(20);
    mapImageFileName_->setEditable(true);
    mapImageFileName_->setInsertPolicy(QComboBox::NoInsert);
    mapImageFileName_->setMinimumWidth(491);
    mapImageFileName_->setAcceptDrops(true);
    mapImageFileName_->lineEdit()->setAcceptDrops(false);
    setupFileSystemCompleter(mapImageFileName_);
    mapImageFromFile_->setBuddy(mapImageFileName_);
    mapImageFileNameBrowse_ = new QPushButton(tr("&Browse..."), mapImageGroup_);
    mapImageFileNameBrowse_->setMinimumWidth(97);
    mapImageFileFormatLabel_ = new QLabel(tr("File forma&t:"), mapImageGroup_);
    mapImageFileFormatComboBox_ = new QComboBox(mapImageGroup_);
    mapImageFileFormatComboBox_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    mapImageFileFormatComboBox_->setMinimumContentsLength(20);
    mapImageFileFormatLabel_->setBuddy(mapImageFileFormatComboBox_);
    imageSizeLabel_ = new QLabel(mapImageGroup_);
    imageSizeLabel_->setTextFormat(Qt::RichText);
    imageSizeLabel_->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);

    // FastRoute: PDF page / resolution.
    pdfOptions_ = new QWidget(mapImageGroup_);
    auto* pdfLayout = new QHBoxLayout(pdfOptions_);
    pdfLayout->setContentsMargins(0, 0, 0, 0);
    auto* pdfPageLabel = new QLabel(tr("PDF &page:"), pdfOptions_);
    pdfPage_ = new QSpinBox(pdfOptions_);
    pdfPage_->setRange(1, 1);
    pdfPage_->setKeyboardTracking(false);
    pdfPageLabel->setBuddy(pdfPage_);
    pdfPageCountLabel_ = new QLabel(pdfOptions_);
    auto* pdfDpiLabel = new QLabel(tr("&Resolution (DPI):"), pdfOptions_);
    pdfDpi_ = new QSpinBox(pdfOptions_);
    pdfDpi_->setRange(36, 1200);
    pdfDpi_->setSingleStep(50);
    pdfDpi_->setValue(300);
    pdfDpi_->setKeyboardTracking(false);
    pdfDpiLabel->setBuddy(pdfDpi_);
    pdfLayout->addWidget(pdfPageLabel);
    pdfLayout->addWidget(pdfPage_);
    pdfLayout->addWidget(pdfPageCountLabel_);
    pdfLayout->addSpacing(19);
    pdfLayout->addWidget(pdfDpiLabel);
    pdfLayout->addWidget(pdfDpi_);
    pdfLayout->addStretch();
    pdfOptions_->setVisible(false);

    auto* mapLayout = new QGridLayout(mapImageGroup_);
    mapLayout->setHorizontalSpacing(6);
    mapLayout->setColumnMinimumWidth(0, 100);
    mapLayout->addWidget(mapImageFromFile_, 0, 0);
    mapLayout->addWidget(mapImageFileName_, 0, 1);
    mapLayout->addWidget(mapImageFileNameBrowse_, 0, 2);
    mapLayout->addWidget(mapImageFileFormatLabel_, 1, 0);
    mapLayout->addWidget(mapImageFileFormatComboBox_, 1, 1);
    mapLayout->addWidget(pdfOptions_, 2, 1);
    mapLayout->addWidget(imageSizeLabel_, 3, 1);
    mapLayout->setColumnStretch(1, 1);

    // --- Route ---
    routeGroup_ = new QGroupBox(tr("Route"), this);
    routeFromGpsDevice_ = new QRadioButton(tr("From &GPS device:"), routeGroup_);
    routeFromGpsDevice_->setChecked(true);
    routeGpsDevice_ = new QComboBox(routeGroup_);
    routeGpsDevice_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    routeGpsDevice_->setMinimumContentsLength(20);
    routeGpsDevice_->setMinimumWidth(491);
    refreshButton_ = new QPushButton(tr("&Refresh"), routeGroup_);
    refreshButton_->setMinimumWidth(97);
    routeFromFile_ = new QRadioButton(tr("From fil&e:"), routeGroup_);
    routeFileName_ = new QComboBox(routeGroup_);
    routeFileName_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    routeFileName_->setMinimumContentsLength(20);
    routeFileName_->setEditable(true);
    routeFileName_->setInsertPolicy(QComboBox::NoInsert);
    setupFileSystemCompleter(routeFileName_);
    routeFileNameBrowse_ = new QPushButton(tr("Bro&wse..."), routeGroup_);
    routeFileNameBrowse_->setMinimumWidth(97);
    routeFileFormatLabel_ = new QLabel(tr("File for&mat:"), routeGroup_);
    routeFileFormatComboBox_ = new QComboBox(routeGroup_);
    routeFileFormatComboBox_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    routeFileFormatComboBox_->setMinimumContentsLength(20);
    routeFileFormatLabel_->setBuddy(routeFileFormatComboBox_);

    auto* routeLayout = new QGridLayout(routeGroup_);
    routeLayout->setHorizontalSpacing(6);
    routeLayout->setColumnMinimumWidth(0, 100);
    routeLayout->addWidget(routeFromGpsDevice_, 0, 0);
    routeLayout->addWidget(routeGpsDevice_, 0, 1);
    routeLayout->addWidget(refreshButton_, 0, 2);
    routeLayout->addWidget(routeFromFile_, 1, 0);
    routeLayout->addWidget(routeFileName_, 1, 1);
    routeLayout->addWidget(routeFileNameBrowse_, 1, 2);
    routeLayout->addWidget(routeFileFormatLabel_, 2, 0);
    routeLayout->addWidget(routeFileFormatComboBox_, 2, 1);
    routeLayout->setColumnStretch(1, 1);

    // --- Person ---
    personGroup_ = new QGroupBox(tr("Person"), this);
    personNameLabel_ = new QLabel(tr("&Name:"), personGroup_);
    persons_ = new QComboBox(personGroup_);
    persons_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    persons_->setMinimumContentsLength(20);
    persons_->setEditable(true);
    persons_->setInsertPolicy(QComboBox::NoInsert);
    persons_->setMinimumWidth(491);
    personNameLabel_->setBuddy(persons_);
    auto* personLayout = new QGridLayout(personGroup_);
    personLayout->setHorizontalSpacing(6);
    personLayout->setColumnMinimumWidth(0, 100);
    personLayout->addWidget(personNameLabel_, 0, 0);
    personLayout->addWidget(persons_, 0, 1);
    personLayout->setColumnMinimumWidth(2, 97);
    personLayout->setColumnStretch(1, 1);
    // Align the label column of the person group with the other groups.
    personLayout->addItem(new QSpacerItem(97, 0), 0, 2);

    ok_ = new QPushButton(tr("OK"), this);
    ok_->setDefault(true);
    cancel_ = new QPushButton(tr("Cancel"), this);
    auto* buttons = new QHBoxLayout;
    buttons->addStretch();
    buttons->addWidget(ok_);
    buttons->addWidget(cancel_);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 12, 6, 10);
    layout->addWidget(mapImageGroup_);
    layout->addWidget(routeGroup_);
    layout->addWidget(personGroup_);
    layout->addStretch();
    layout->addLayout(buttons);
    layout->setSizeConstraint(QLayout::SetFixedSize);  // MinimumSize == MaximumSize in the original

    // Tab order like the designer (map, route, person, OK, Cancel).
    setTabOrder(mapImageFileName_, mapImageFileNameBrowse_);
    setTabOrder(mapImageFileNameBrowse_, mapImageFileFormatComboBox_);
    setTabOrder(mapImageFileFormatComboBox_, pdfPage_);
    setTabOrder(pdfPage_, pdfDpi_);
    setTabOrder(pdfDpi_, routeFromGpsDevice_);
    setTabOrder(routeFromGpsDevice_, routeGpsDevice_);
    setTabOrder(routeGpsDevice_, refreshButton_);
    setTabOrder(refreshButton_, routeFromFile_);
    setTabOrder(routeFromFile_, routeFileName_);
    setTabOrder(routeFileName_, routeFileNameBrowse_);
    setTabOrder(routeFileNameBrowse_, routeFileFormatComboBox_);
    setTabOrder(routeFileFormatComboBox_, persons_);
    setTabOrder(persons_, ok_);
    setTabOrder(ok_, cancel_);

    connect(ok_, &QPushButton::clicked, this, &CreateNewForm::okClick);
    connect(cancel_, &QPushButton::clicked, this, &QDialog::reject);
    connect(mapImageFileNameBrowse_, &QPushButton::clicked, this, &CreateNewForm::mapImageFileNameBrowseClick);
    connect(routeFileNameBrowse_, &QPushButton::clicked, this, &CreateNewForm::routeFileNameBrowseClick);
    connect(routeFromFile_, &QRadioButton::toggled, this, [this] { updateUI(); });
    connect(routeFromGpsDevice_, &QRadioButton::toggled, this, &CreateNewForm::routeFromGpsDeviceCheckedChanged);
    connect(routeFileName_, &QComboBox::editTextChanged, this, [this] { updateRouteFileFormat(); });
    connect(mapImageFileName_, &QComboBox::editTextChanged, this, [this] { updateMapImageFileFormat(); });
    connect(mapImageFileName_, &QComboBox::activated, this, [this] { loadImage(); });  // SelectedValueChanged
    connect(refreshButton_, &QPushButton::clicked, this, &CreateNewForm::refreshButtonClick);
    connect(imageSizeLabel_, &QLabel::linkActivated, this, [this] { imageSizeLabelLinkClicked(); });
    connect(pdfPage_, &QSpinBox::valueChanged, this, [this] { pdfOptionsChanged(); });
    connect(pdfDpi_, &QSpinBox::valueChanged, this, [this] { pdfOptionsChanged(); });

    mapImageFileName_->installEventFilter(this);
    mapImageFileName_->lineEdit()->installEventFilter(this);
}

bool CreateNewForm::eventFilter(QObject* watched, QEvent* event) {
    if (watched == mapImageFileName_ || watched == mapImageFileName_->lineEdit()) {
        switch (event->type()) {
            case QEvent::FocusOut:  // mapImageFileName_Leave
                if (watched == mapImageFileName_->lineEdit() && !mapImageFileName_->view()->isVisible()) loadImage();
                break;
            case QEvent::DragEnter:
            case QEvent::DragMove: {
                auto* e = static_cast<QDragMoveEvent*>(event);
                e->setDropAction((e->possibleActions() & Qt::MoveAction) ? Qt::MoveAction : e->proposedAction());
                e->accept();
                return true;
            }
            case QEvent::Drop: {
                auto* e = static_cast<QDropEvent*>(event);
                const std::vector<QString> dropped = DragDropManager().getDroppedFileNames(e->mimeData());
                if (!dropped.empty()) {
                    mapImageFileName_->setEditText(dropped[0]);
                    loadImage();
                }
                e->acceptProposedAction();
                return true;
            }
            default: break;
        }
    }
    return QDialog::eventFilter(watched, event);
}

// --- public properties ----------------------------------------------------------------------------------------

SessionPersonPtr CreateNewForm::person() const {
    const int index = persons_->currentIndex();
    if (index >= 0 && index < static_cast<int>(personList_.size()) && persons_->currentText() == persons_->itemText(index)) {
        return personList_[static_cast<size_t>(index)];
    }
    auto p = std::make_shared<SessionPerson>();
    p->setName(persons_->currentText());
    return p;
}

void CreateNewForm::setPerson(const SessionPersonPtr& v) {
    const auto it = std::find(personList_.begin(), personList_.end(), v);
    if (it != personList_.end()) persons_->setCurrentIndex(static_cast<int>(it - personList_.begin()));
}

QString CreateNewForm::fileNameProposal() const {
    const QString text = mapImageFileName_->currentText();
    if (!text.isEmpty()) return QFileInfo(text).completeBaseName() + ".qrt";
    return Strings::Untitled() + ".qrt";
}

void CreateNewForm::setPersons(const std::vector<SessionPersonPtr>& personList) {
    persons_->clear();
    personList_.clear();
    if (!personList.empty()) {
        personList_ = personList;
        for (const auto& p : personList) persons_->addItem(p ? p->toString() : QString());
        persons_->setCurrentIndex(0);
    }
}

DocumentPtr CreateNewForm::document(const DocumentSettingsPtr& settings) const {
    if (!accepted_ || !map_ || !importResult_) return nullptr;
    const DocumentSettingsPtr s = settings ? settings
                                           : (applicationSettings_->defaultDocumentSettings() ? applicationSettings_->defaultDocumentSettings()->copy()
                                                                                              : std::make_shared<DocumentSettings>());
    // C#: InitialTransformation.ProjectionOrigin is null for a default Transformation (no georeferenced map).
    std::optional<LongLat> projectionOrigin;
    if (initialTransformation_ && !initialTransformation_->transformationMatrix().isNull()) projectionOrigin = initialTransformation_->projectionOrigin();
    auto doc = std::make_shared<Document>(map_, importResult_->route(), importResult_->laps(),
                                          initialTransformation_ ? initialTransformation_->transformationMatrix() : GeneralMatrix(),
                                          projectionOrigin, s);
    if (doc->sessions() && doc->sessions()->count() > 0) (*doc->sessions())[0]->sessionInfo()->setPerson(person());
    return doc;
}

int CreateNewForm::pdfPage() const { return pdfPage_->value(); }
void CreateNewForm::setPdfPage(int page) { pdfPage_->setValue(page); }
int CreateNewForm::pdfDpi() const { return pdfDpi_->value(); }
void CreateNewForm::setPdfDpi(int dpi) { pdfDpi_->setValue(dpi); }
bool CreateNewForm::pdfOptionsVisible() const { return mapIsPdf_; }

QString CreateNewForm::mapImageFileName() const { return mapImageFileName_->currentText(); }

void CreateNewForm::setMapImageFileName(const QString& fileName) {
    mapImageFileName_->setEditText(fileName);
    loadImage();
}

QString CreateNewForm::routeFileName() const { return routeFileName_->currentText(); }
void CreateNewForm::setRouteFileName(const QString& fileName) { routeFileName_->setEditText(fileName); }
bool CreateNewForm::routeFromFile() const { return routeFromFile_->isChecked(); }

void CreateNewForm::setRouteFromFile(bool fromFile) {
    Q_UNUSED(fromFile);  // FastRoute: no GPS device option
    routeFromFile_->setChecked(true);
}

QString CreateNewForm::imageSizeLabelText() const {
    QString t = imageSizeLabel_->text();
    t.remove(QRegularExpression("<[^>]*>"));
    return t;
}

// --- event handlers ------------------------------------------------------------------------------------------

bool CreateNewForm::importFiles() {
    okClick();
    return accepted_;
}

void CreateNewForm::okClick() {
    if (import() == QDialog::Accepted) {
        accepted_ = true;
        accept();
    }
}

void CreateNewForm::mapImageFileNameBrowseClick() {
    std::vector<QString> filters;
    for (const auto& f : supportedMapImageFileFormats_) filters.push_back(f->fileFilter());
    const QStringList qtFilters = winFormsFilterToQtFilters(fileFiltersJoined(filters));
    QFileDialog dialog(this, Strings::SelectMapImageFile());
    dialog.setFileMode(QFileDialog::ExistingFile);
    dialog.setNameFilters(qtFilters);
    const int index = mapImageFileFormatComboBox_->currentIndex();
    if (index >= 0 && index < qtFilters.size()) dialog.selectNameFilter(qtFilters[index]);
    const auto& folders = applicationSettings_->initialFolders();
    const auto it = folders.find(ApplicationSettings::FileDialogType::ImportMapImage);
    if (it != folders.end()) dialog.setDirectory(it->second);
    if (dialog.exec() == QDialog::Accepted && !dialog.selectedFiles().isEmpty()) {
        const QString fileName = QDir::toNativeSeparators(dialog.selectedFiles().first());
        mapImageFileName_->setEditText(fileName);
        const int filterIndex = static_cast<int>(qtFilters.indexOf(dialog.selectedNameFilter()));
        if (filterIndex >= 0) mapImageFileFormatComboBox_->setCurrentIndex(filterIndex);
        applicationSettings_->initialFolders()[ApplicationSettings::FileDialogType::ImportMapImage] =
            QDir::toNativeSeparators(QFileInfo(fileName).absolutePath());
        loadImage();
    }
}

void CreateNewForm::routeFileNameBrowseClick() {
    std::vector<QString> filters;
    for (const auto& f : supportedRouteFileFormats_) filters.push_back(f->fileFilter());
    const QStringList qtFilters = winFormsFilterToQtFilters(fileFiltersJoined(filters));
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
        routeFileName_->setEditText(fileName);
        const int filterIndex = static_cast<int>(qtFilters.indexOf(dialog.selectedNameFilter()));
        if (filterIndex >= 0) routeFileFormatComboBox_->setCurrentIndex(filterIndex);
        applicationSettings_->initialFolders()[ApplicationSettings::FileDialogType::ImportRoute] =
            QDir::toNativeSeparators(QFileInfo(fileName).absolutePath());
    }
}

void CreateNewForm::routeFromGpsDeviceCheckedChanged() {
    if (routeFromGpsDevice_->isChecked()) searchForGPSDevices();
    updateUI();
}

void CreateNewForm::refreshButtonClick() {
    RefreshDevicesProgressIndicator indicator(this);
    routeGpsDevice_->clear();
    listedGPSDevices_.clear();
    SupportedImportFormatManager::startRefreshGPSDevices();
    indicator.exec();
    searchForGPSDevices();
}

void CreateNewForm::imageSizeLabelLinkClicked() {
    try {
        const QImage image = getImageFromBytes(originalMapBytes_, selectedImageFileFormat());
        if (image.isNull()) return;
        ImageManipulator imageManipulator(image, imageScale_, imageRotationInDegrees_, imageCropRectangle_, this);
        if (imageManipulator.exec() == QDialog::Accepted) {
            transformedImage_ = imageManipulator.manipulatedImage();
            imageScale_ = imageManipulator.imageScale();
            imageRotationInDegrees_ = imageManipulator.imageRotationInDegrees();
            imageCropRectangle_ = imageManipulator.imageCropRectangle();
            updateImageSizeLabel();
        }
    } catch (...) {
    }
}

void CreateNewForm::pdfOptionsChanged() {
    // FastRoute: re-render the PDF page with the new options; manipulations are reset like for a newly loaded image.
    if (!mapIsPdf_ || !hasOriginalMapBytes_) return;
    transformedImage_ = getImageFromBytes(originalMapBytes_, selectedImageFileFormat());
    imageScale_ = 1.0;
    imageRotationInDegrees_ = 0.0;
    imageCropRectangle_.reset();
    updateImageSizeLabel();
}

// --- image loading ---------------------------------------------------------------------------------------------

void CreateNewForm::loadImage() {
    const QString text = mapImageFileName_->currentText();
    if (imageFileNameSet_ && text == imageFileName_) return;
    imageFileName_ = text;
    imageFileNameSet_ = true;
    originalMapBytes_.clear();
    hasOriginalMapBytes_ = false;
    transformedImage_ = QImage();
    mapIsPdf_ = false;
    updatePdfOptions();
    if (imageLoader_) {
        imageLoader_->dispose();
        imageLoader_->disconnect(this);
        imageLoader_->deleteLater();
        imageLoader_ = nullptr;
    }
    if (!tempMapFileName_.isEmpty()) {
        QFile::remove(tempMapFileName_);
        tempMapFileName_.clear();
    }
    updateImageSizeLabel();
    imageLoader_ = new FileLoader(imageFileName_, this);
    connect(imageLoader_, &FileLoader::loaded, this, &CreateNewForm::imageLoaded);
    connect(imageLoader_, &FileLoader::error, this, &CreateNewForm::imageLoadingError);
    connect(imageLoader_, &FileLoader::progressChanged, this, &CreateNewForm::imageLoadingProgressChanged);
    loadingImageNow_ = true;
    loadingImageProgressChangedEventArgs_.reset();
    imageLoader_->load();
}

void CreateNewForm::imageLoadingError(const ErrorEventArgs& e) {
    originalMapBytes_.clear();
    hasOriginalMapBytes_ = false;
    transformedImage_ = QImage();
    loadingImageNow_ = false;
    imageSourceType_ = e.sourceType;
    updateImageSizeLabel();
}

void CreateNewForm::imageLoadingProgressChanged(const DownloadProgressChangedEventArgs& e) {
    if ((DateTime::now() - lastLabelUpdate_).totalMilliseconds() > 200.0) {
        loadingImageProgressChangedEventArgs_ = e;
        updateImageSizeLabel();
        lastLabelUpdate_ = DateTime::now();
    }
}

void CreateNewForm::imageLoaded(const LoadedEventArgs& e) {
    loadingImageNow_ = false;
    originalMapBytes_ = e.data;
    hasOriginalMapBytes_ = true;
    imageSourceType_ = e.sourceType;
    updatePdfOptions();
    transformedImage_ = getImageFromBytes(e.data, selectedImageFileFormat());
    imageScale_ = 1.0;
    imageRotationInDegrees_ = 0.0;
    imageCropRectangle_.reset();
    updateImageSizeLabel();
}

void CreateNewForm::updatePdfOptions() {
    // FastRoute: page / resolution controls for PDF maps.
    int pageCount = 0;
    if (hasOriginalMapBytes_ && selectedImageFileFormat() == ImageFileFormat::ImageFile &&
        io::detectImageFormat(originalMapBytes_, imageFileName_) == QLatin1String("pdf")) {
        pageCount = io::pdfPageCount(originalMapBytes_);
    }
    mapIsPdf_ = pageCount > 0;
    {
        const QSignalBlocker b(pdfPage_);
        pdfPage_->setRange(1, std::max(1, pageCount));
        if (mapIsPdf_) pdfPage_->setValue(1);
    }
    pdfPageCountLabel_->setText(mapIsPdf_ ? tr("of %1").arg(pageCount) : QString());
    pdfOptions_->setVisible(mapIsPdf_);
}

// --- import ----------------------------------------------------------------------------------------------------

QDialog::DialogCode CreateNewForm::import() {
    const QString mapText = mapImageFileName_->currentText();
    // FastRoute: make sure the typed file name has been loaded (the original relied on the Leave event).
    if (!mapText.isEmpty() && (!imageFileNameSet_ || mapText != imageFileName_)) loadImage();

    if (imageSourceType_ != SourceType::Url && !mapText.isEmpty() && !QFileInfo(mapText).isFile()) {
        QMessageBox::critical(this, Strings::InvalidMapImage(), Strings::MapImageFileDoesNotExist());
        return QDialog::Rejected;
    }
    if (routeFromFile_->isChecked() && !QFileInfo(routeFileName_->currentText()).isFile()) {
        QMessageBox::critical(this, Strings::InvalidRoute(), Strings::RouteFileDoesNotExist());
        return QDialog::Rejected;
    }
    ImportResultPtr result = importedRoute_;
    QDialog::DialogCode dialogResult = QDialog::Accepted;
    if (!result) dialogResult = importRoute(result);
    if (dialogResult != QDialog::Accepted) return dialogResult;

    try {
        map_.reset();
        if (mapText.isEmpty()) {
            QImage image(1500, 1500, QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::white);
            map_ = std::make_shared<Map>(image);
        } else if (!imageHasBeenTransformed()) {
            createMapAndSetInitialTransformations();
        } else {
            map_ = std::make_shared<Map>(transformedImage_.copy());
        }
        // FastRoute: the original continued with a null map (and crashed later) when the image could not be read.
        if (!map_ || map_->image().isNull()) throw Exception(Strings::InvalidMapImage());
    } catch (const fr::Exception& e) {
        unsetCursor();
        showExceptionMessage(this, e.message(), Strings::InvalidMapImage());
        return QDialog::Rejected;
    } catch (const std::exception& e) {
        unsetCursor();
        showExceptionMessage(this, QString::fromLocal8Bit(e.what()), Strings::InvalidMapImage());
        return QDialog::Rejected;
    }
    importResult_ = result;
    if (!mapText.isEmpty()) applicationSettings_->addRecentMapImageFileName(mapText);
    if (routeFromFile_->isChecked()) applicationSettings_->addRecentRouteFileName(routeFileName_->currentText());
    return dialogResult;
}

QDialog::DialogCode CreateNewForm::importRoute(ImportResultPtr& result) {
    IRouteImporterPtr routeImporter;
    if (routeFromFile_->isChecked()) {
        const int index = routeFileFormatComboBox_->currentIndex();
        if (index < 0 || index >= static_cast<int>(supportedRouteFileFormats_.size())) return QDialog::Rejected;
        IRouteFileImporterPtr importer = supportedRouteFileFormats_[static_cast<size_t>(index)]->importer();
        importer->setFileName(routeFileName_->currentText());
        routeImporter = importer;
    } else {
        const int index = routeGpsDevice_->currentIndex();
        if (index < 0 || index >= static_cast<int>(listedGPSDevices_.size())) {
            QMessageBox::critical(this, Strings::InvalidRoute(), Strings::NoGPSDevicesConnectedMessageBox());
            return QDialog::Rejected;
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

    QDialog::DialogCode dialogResult;
    try {
        dialogResult = routeImporter->showPreImportDialogs();
    } catch (const fr::Exception& e) {
        unsetCursor();
        showExceptionMessage(this, e.message(), Strings::InvalidRoute());
        return QDialog::Rejected;
    } catch (const std::exception& e) {
        unsetCursor();
        showExceptionMessage(this, QString::fromLocal8Bit(e.what()), Strings::InvalidRoute());
        return QDialog::Rejected;
    }
    if (dialogResult != QDialog::Accepted) return dialogResult;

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
    result = routeImporter->importResult();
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
        return QDialog::Rejected;
    }
    return QDialog::Accepted;
}

QString CreateNewForm::localMapFileName() {
    if (imageSourceType_ == SourceType::Disk && QFileInfo(imageFileName_).isFile()) return imageFileName_;
    if (!tempMapFileName_.isEmpty()) return tempMapFileName_;
    QString suffix = QFileInfo(QUrl(imageFileName_).path()).suffix();
    QTemporaryFile file(QDir::tempPath() + "/FastRoute_map_XXXXXX" + (suffix.isEmpty() ? QString() : "." + suffix));
    file.setAutoRemove(false);
    if (!file.open()) return QString();
    file.write(originalMapBytes_);
    file.close();
    tempMapFileName_ = file.fileName();
    return tempMapFileName_;
}

void CreateNewForm::createMapAndSetInitialTransformations() {
    if (!hasOriginalMapBytes_) throw Exception(Strings::MapImageFileDoesNotExist());
    switch (selectedImageFileFormat()) {
        case ImageFileFormat::ImageFile: {
            if (mapIsPdf_) {
                // FastRoute: render the selected PDF page; the map stores the rendered (PNG) bytes.
                io::ImageLoadOptions opts;
                opts.pdfPage = pdfPage_->value() - 1;
                opts.pdfDpi = pdfDpi_->value();
                const io::LoadedImage loaded = io::loadImage(originalMapBytes_, imageFileName_, opts);
                map_ = std::make_shared<Map>(loaded.compatibleBytes.isEmpty() ? originalMapBytes_ : loaded.compatibleBytes);
            } else {
                map_ = std::make_shared<Map>(originalMapBytes_);
            }
            // QuickRouteJpegExtensionData.FromStream(...).Sessions.CalculateAverageTransformation()
            if (!io::extractQuickRouteJpegData(originalMapBytes_).isEmpty()) {
                const QString localFile = localMapFileName();
                if (!localFile.isEmpty()) {
                    const DocumentPtr doc = io::openJpeg(localFile, std::make_shared<DocumentSettings>());
                    if (doc && doc->sessions() && doc->sessions()->count() > 0) {
                        if (TransformationPtr t = doc->sessions()->calculateAverageTransformation()) initialTransformation_ = t;
                    }
                }
            }
            break;
        }
        case ImageFileFormat::QuickRouteFile: {
            const QString localFile = localMapFileName();
            const DocumentPtr document = localFile.isEmpty() ? nullptr : Document::openFromQrt(localFile);
            if (document) {
                map_ = document->map();
                if (TransformationPtr t = document->sessions()->calculateAverageTransformation()) initialTransformation_ = t;
            }
            break;
        }
        case ImageFileFormat::KmzFile: {
            KmzDocument kmzDocument(originalMapBytes_);
            if (!kmzDocument.imageStream().isEmpty()) {
                map_ = std::make_shared<Map>(kmzDocument.imageStream());
                initialTransformation_ = kmzDocument.transformation();
            }
            break;
        }
    }
}

// --- UI helpers ------------------------------------------------------------------------------------------------

void CreateNewForm::updateUI() {
    routeFileName_->setEnabled(routeFromFile_->isChecked());
    routeFileNameBrowse_->setEnabled(routeFromFile_->isChecked());
    routeFileFormatComboBox_->setEnabled(routeFromFile_->isChecked());
    routeGpsDevice_->setEnabled(routeFromGpsDevice_->isChecked());
    refreshButton_->setEnabled(routeFromGpsDevice_->isChecked());
}

bool CreateNewForm::searchForGPSDevices() {
    routeGpsDevice_->clear();
    listedGPSDevices_ = SupportedImportFormatManager::searchForGPSDevices();
    const bool found = !listedGPSDevices_.empty();
    if (!found) {
        routeGpsDevice_->addItem(Strings::NoGPSDevicesConnected());
    } else {
        for (const auto& d : listedGPSDevices_) routeGpsDevice_->addItem(d->toString());
    }
    routeGpsDevice_->setCurrentIndex(0);
    return found;
}

void CreateNewForm::updateRouteFileFormat() {
    // FastRoute: picks the specific format (the list starts with "All supported route files", which would match
    // every extension); matching is case-insensitive.
    const RouteFileFormatPtr format = SupportedImportFormatManager::findRouteFileFormat(routeFileName_->currentText(), supportedRouteFileFormats_);
    if (!format) return;
    const auto it = std::find(supportedRouteFileFormats_.begin(), supportedRouteFileFormats_.end(), format);
    if (it != supportedRouteFileFormats_.end()) routeFileFormatComboBox_->setCurrentIndex(static_cast<int>(it - supportedRouteFileFormats_.begin()));
}

void CreateNewForm::updateMapImageFileFormat() {
    const QString text = mapImageFileName_->currentText();
    for (size_t i = 0; i < supportedMapImageFileFormats_.size(); i++) {
        if (supportedMapImageFileFormats_[i]->matches(text)) {
            mapImageFileFormatComboBox_->setCurrentIndex(static_cast<int>(i));
            return;
        }
    }
}

void CreateNewForm::updateImageSizeLabel() {
    if (loadingImageNow_ && loadingImageProgressChangedEventArgs_) {
        imageSizeLabel_->setText(QString("%1: %2 %").arg(Strings::DownloadingImage()).arg(loadingImageProgressChangedEventArgs_->progressPercentage)
                                     .toHtmlEscaped());
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
        return;
    }
    if (transformedImage_.isNull()) {
        imageSizeLabel_->setText(QString());
        return;
    }
    QString text = QString("%1: %2 x %3").arg(Strings::ImageSize()).arg(transformedImage_.width()).arg(transformedImage_.height());
    if (imageScale_ != 1.0 || imageRotationInDegrees_ != 0.0) {
        const QString scaleText = imageScale_ == 1.0 ? QString() : QLocale().toString(static_cast<qlonglong>(std::nearbyint(imageScale_ * 100.0))) + " %";
        const QString separator = (imageScale_ == 1.0 || imageRotationInDegrees_ == 0.0) ? QString() : QStringLiteral(", ");
        const QString rotationText = imageRotationInDegrees_ == 0.0 ? QString() : QString::number(imageRotationInDegrees_) + QChar(0x00B0);
        text += QString(" (%1%2%3)").arg(scaleText, separator, rotationText);
    }
    text += ". ";
    imageSizeLabel_->setText(text.toHtmlEscaped() + "<a href=\"change\">" + Strings::Change().toHtmlEscaped() + "</a>");
}

ImageFileFormat CreateNewForm::selectedImageFileFormat() const {
    switch (mapImageFileFormatComboBox_->currentIndex()) {
        case 1: return ImageFileFormat::QuickRouteFile;
        case 2: return ImageFileFormat::KmzFile;
        default: return ImageFileFormat::ImageFile;
    }
}

bool CreateNewForm::imageHasBeenTransformed() const {
    if (imageScale_ == 1.0 && imageRotationInDegrees_ == 0.0) return imageCropRectangle_.has_value();
    return true;
}

QImage CreateNewForm::getImageFromBytes(const QByteArray& bytes, ImageFileFormat fileFormat) const {
    try {
        switch (fileFormat) {
            case ImageFileFormat::ImageFile: {
                io::ImageLoadOptions opts;
                opts.pdfPage = std::max(0, pdfPage_->value() - 1);
                opts.pdfDpi = pdfDpi_->value();
                return io::loadImage(bytes, imageFileName_, opts).image;
            }
            case ImageFileFormat::QuickRouteFile: {
                const QString localFile = const_cast<CreateNewForm*>(this)->localMapFileName();
                if (localFile.isEmpty()) return QImage();
                const DocumentPtr document = Document::openFromQrt(localFile);
                return document && document->map() ? document->map()->image() : QImage();
            }
            case ImageFileFormat::KmzFile: {
                KmzDocument kmzDocument(bytes);
                if (!kmzDocument.imageStream().isEmpty()) return io::loadImage(kmzDocument.imageStream()).image;
                break;
            }
        }
    } catch (...) {
    }
    return QImage();
}

}  // namespace fr::ui
