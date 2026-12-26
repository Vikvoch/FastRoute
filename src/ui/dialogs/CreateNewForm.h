// Port of QuickRoute.UI.Forms.CreateNewForm (the "New document" wizard: map image + route + person).
//
// FastRoute additions: HEIC/HEIF/WebP/PDF map images (fr::io::loadImage); for PDF files a page number and a
// resolution (DPI) control are shown. document() creates the new document after exec() == Accepted.
//
// Util.ApplicationSettings (a global in the original) is passed to the constructor; when null, a private default
// ApplicationSettings object is used (recent files / initial folders are then not persisted).
#pragma once

#include "core/Foundation.h"
#include "core/Fwd.h"
#include "core/importers/ImportersFwd.h"
#include "ui/dialogs/FileLoader.h"

#include <QDialog>
#include <QImage>
#include <QRect>

#include <optional>
#include <vector>

class QComboBox;
class QLabel;
class QPushButton;
class QRadioButton;
class QSpinBox;
class QWidget;

namespace fr::ui {

class CreateNewForm : public QDialog {
    Q_OBJECT

public:
    explicit CreateNewForm(const QString& initialRouteFileName = QString(), const ApplicationSettingsPtr& applicationSettings = nullptr,
                           QWidget* parent = nullptr);
    ~CreateNewForm() override;

    // Results (valid after exec() == Accepted), like the C# properties.
    const MapPtr& map() const { return map_; }
    const importers::ImportResultPtr& importResult() const { return importResult_; }
    const TransformationPtr& initialTransformation() const { return initialTransformation_; }

    // The selected person, or a new person with the typed name.
    SessionPersonPtr person() const;
    void setPerson(const SessionPersonPtr& v);
    QString fileNameProposal() const;
    void setPersons(const std::vector<SessionPersonPtr>& personList);

    // FastRoute convenience: the new document exactly as Main.NewDocument creates it
    // (new Document(Map, ImportResult.Route, ImportResult.Laps, InitialTransformation..., settings) with the
    // person set on the first session). settings == nullptr: a copy of applicationSettings->defaultDocumentSettings().
    // Returns nullptr if the dialog was not accepted.
    DocumentPtr document(const DocumentSettingsPtr& settings = nullptr) const;

    // FastRoute: OK without showing the dialog, for files chosen elsewhere (setMapImageFileName, setRouteFileName).
    // False if the import failed (the error has been shown).
    bool importFiles();
    // FastRoute: reads only the map image (map(), initialTransformation()) or only the route (importResult()), to replace
    // the one of an open document. False if that failed or was cancelled (an error has been shown).
    bool readMap();
    bool readRoute();
    // FastRoute: uses this result instead of reading the route file (again), so that an activity is chosen only once.
    void setImportedRoute(const importers::ImportResultPtr& result) { importedRoute_ = result; }

    // FastRoute: PDF map options (only used when the map image is a PDF). Page is 1-based.
    int pdfPage() const;
    void setPdfPage(int page);
    int pdfDpi() const;
    void setPdfDpi(int dpi);
    bool pdfOptionsVisible() const;

    // Programmatic access to the input controls (tests, drag & drop from the main window).
    QString mapImageFileName() const;
    void setMapImageFileName(const QString& fileName);  // also loads the image
    QString routeFileName() const;
    void setRouteFileName(const QString& fileName);
    bool routeFromFile() const;
    void setRouteFromFile(bool fromFile);
    // The currently loaded (and possibly manipulated) map image; null if none.
    const QImage& transformedImage() const { return transformedImage_; }
    QString imageSizeLabelText() const;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    // FastRoute: map and route files can be dropped anywhere on the window.
    void dragEnterEvent(QDragEnterEvent* e) override;
    void dropEvent(QDropEvent* e) override;

private:
    void initializeComponent();
    // Sorts files into the map and the route; `onRoute` decides about files that can be both.
    void setFiles(const std::vector<QString>& fileNames, bool onRoute);
    void okClick();
    void browseFiles(bool forRoute);
    void routeFromGpsDeviceCheckedChanged();
    void refreshButtonClick();
    void imageSizeLabelLinkClicked();
    void pdfOptionsChanged();

    void loadImage();
    void imageLoadingError(const ErrorEventArgs& e);
    void imageLoadingProgressChanged(const DownloadProgressChangedEventArgs& e);
    void imageLoaded(const LoadedEventArgs& e);

    QDialog::DialogCode import();
    QDialog::DialogCode importRoute(importers::ImportResultPtr& result);
    void createMapAndSetInitialTransformations();
    void updateUI();
    bool searchForGPSDevices();
    void updateImageSizeLabel();
    void updatePdfOptions();
    ImageFileFormat selectedImageFileFormat() const;
    bool imageHasBeenTransformed() const;
    QImage getImageFromBytes(const QByteArray& bytes, ImageFileFormat fileFormat) const;
    // The map file on disk (a temporary copy for downloaded files); empty on failure.
    QString localMapFileName();

    ApplicationSettingsPtr applicationSettings_;

    QComboBox* mapImageFileName_ = nullptr;
    QPushButton* mapImageFileNameBrowse_ = nullptr;
    QLabel* imageSizeLabel_ = nullptr;
    QWidget* pdfOptions_ = nullptr;
    QSpinBox* pdfPage_ = nullptr;
    QSpinBox* pdfDpi_ = nullptr;
    QLabel* pdfPageCountLabel_ = nullptr;

    QRadioButton* routeFromGpsDevice_ = nullptr;
    QRadioButton* routeFromFile_ = nullptr;
    QComboBox* routeGpsDevice_ = nullptr;
    QPushButton* refreshButton_ = nullptr;
    QComboBox* routeFileName_ = nullptr;
    QPushButton* routeFileNameBrowse_ = nullptr;

    QComboBox* persons_ = nullptr;
    std::vector<SessionPersonPtr> personList_;

    QPushButton* ok_ = nullptr;
    QPushButton* cancel_ = nullptr;

    std::vector<importers::FileFormatPtr> supportedMapImageFileFormats_;
    std::vector<importers::RouteFileFormatPtr> supportedRouteFileFormats_;
    std::vector<importers::GPSDevicePtr> supportedGPSDevices_;
    std::vector<importers::GPSDevicePtr> listedGPSDevices_;

    MapPtr map_;
    importers::ImportResultPtr importResult_;
    importers::ImportResultPtr importedRoute_;
    TransformationPtr initialTransformation_;

    QImage transformedImage_;
    QByteArray originalMapBytes_;  // empty = C# null
    bool hasOriginalMapBytes_ = false;
    QString imageFileName_;
    bool imageFileNameSet_ = false;
    double imageRotationInDegrees_ = 0.0;
    double imageScale_ = 1.0;
    std::optional<QRect> imageCropRectangle_;
    std::optional<SourceType> imageSourceType_;
    bool loadingImageNow_ = false;
    std::optional<DownloadProgressChangedEventArgs> loadingImageProgressChangedEventArgs_;
    DateTime lastLabelUpdate_;
    FileLoader* imageLoader_ = nullptr;
    bool mapIsPdf_ = false;
    QString tempMapFileName_;
    bool accepted_ = false;
};

// Shows an exception message box (C# Util.ShowExceptionMessageBox) for the dialogs in this module.
void showExceptionMessage(QWidget* parent, const QString& exceptionMessage, const QString& title);

}  // namespace fr::ui
