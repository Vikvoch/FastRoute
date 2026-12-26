// Port of QuickRoute.UI.Main (the main window).
#pragma once

#include <QMainWindow>
#include <QPointer>
#include <functional>
#include <optional>
#include <vector>

#include "core/EventDatabase.h"
#include "core/exporters/DatabaseExporter.h"
#include "core/importers/ImportersFwd.h"
#include "core/Foundation.h"
#include "core/Fwd.h"
#include "ui/widgets/Canvas.h"

class QAction;
class QComboBox;
class QDoubleSpinBox;
class QFrame;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QMenu;
class QMenuBar;
class QMimeData;
class QPushButton;
class QSlider;
class QSplitter;
class QAbstractItemView;
class QTreeView;
class QToolBar;
class QToolButton;

namespace fr::exporters {
class ColorRangeProperties;
}
namespace fr::rp {
class RoutePropertyCacheManager;
}

namespace fr::ui {

class ColorRangeIntervalSlider;
class CreateNewForm;
class LineGraphControl;
class ScrollableLabel;
class LapGridModel;
class MomentaneousInfoPanel;
class LapHistogramPanel;
class UpdateChecker;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(const ApplicationSettingsPtr& applicationSettings, QWidget* parent = nullptr);
    ~MainWindow() override;

    const ApplicationSettingsPtr& applicationSettings() const { return applicationSettings_; }

    void updateUI();
    // Main_Load: open the file given on the command line (or start a new document with it as route file).
    // "/openingoogleearth <file>" is handled too (args without the program name).
    void handleCommandLine(const QStringList& args);
    bool openDocumentWithFileName(const QString& fileName, bool querySaveDocument);
    // FastRoute: background check for a newer version (at every start, if enabled in the settings).
    void checkForUpdatesAtStartup();

    // For tests.
    Canvas* canvas() const { return canvas_; }
    QAbstractItemView* lapGrid() const;
    LineGraphControl* lineGraphControl() const { return lineGraph_; }
    bool documentChanged() const { return documentChanged_; }
    void setDocumentChangedForTest(bool v) { documentChanged_ = v; }
    // FastRoute: starts another FastRoute with these arguments; replaced by tests.
    std::function<bool(const QStringList&)> startInstance;

protected:
    void closeEvent(QCloseEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;
    void dragEnterEvent(QDragEnterEvent* e) override;
    void dropEvent(QDropEvent* e) override;
    void changeEvent(QEvent* e) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    friend class LapGridModel;
    friend class MomentaneousInfoPanel;
    friend class LapHistogramPanel;
    enum class SortOrder { Ascending, Descending };

    void initializeComponent();
    void retranslateUi();
    QAction* makeAction(const QString& iconName, bool checkable = false);

    WaypointAttribute selectedColorCodingAttribute() const;
    void setSelectedColorCodingAttribute(WaypointAttribute v);
    std::optional<WaypointAttribute> selectedSecondaryColorCodingAttribute() const;
    void setSelectedSecondaryColorCodingAttribute(std::optional<WaypointAttribute> v);
    bool updatingUINow() const { return updatingUINowCounter_ > 0; }

    void newDocument(const QString& routeFileName = QString());
    void initPersons(CreateNewForm& form);
    // Shows the document of an accepted form.
    void showNewDocument(const CreateNewForm& form);
    // FastRoute: adds an event to the event database and opens its map and route.
    void addEvent(const std::vector<QString>& files = {});
    // FastRoute: the folder of the open document if it has an event.json, otherwise empty.
    QString eventFolder() const;
    // FastRoute: what is known about the open document's event without an event.json.
    database::EventInfo documentEventInfo() const;
    // Also changes the map or the route file of the document. False if cancelled.
    bool editEvent();
    // FastRoute: lets the user choose another map image or route file for the open document and its event.
    // False if the file cannot be read or the user does not want to adjust the route again.
    bool changeMapFile(const QString& fileName);
    bool changeRouteFile(const QString& fileName, const importers::ImportResultPtr& result);
    // FastRoute: rotates, crops or scales the map of the open document; the routes move along.
    void manipulateMap();
    bool confirmNewAdjustment();
    void showChangedDocument();
    void uploadEvent();
    // The maps of an event with a map exchange are each open in their own FastRoute. `fileName` is the map's document;
    // openEventMap() creates it from the image and the recorded route if it is not saved yet.
    void startForMap(const QString& fileName);
    void openEventMap(const QString& fileName);
    void createMapDocument(const QString& folder, const database::EventMap& map);
    // FastRoute: hides what the header can do without when the window is too narrow for all the buttons.
    void fitHeader();
    // The open document as it is on the screen, the others from their files. Throws fr::Exception.
    std::vector<exporters::DatabaseExporter::MapSource> mapsToUpload(const QString& folder) const;
    // The name of the open document's file in the event's folder, also before it is saved.
    QString eventDocument() const;
    void initColorRangeIntervals();
    static std::vector<double> getAutoAdjustColorRangeIntervalPercentages(WaypointAttribute attribute);
    void openDocumentShowDialog();
    void fitMapAfterOpening();
    bool openDocumentWithFileName(const QString& fileName, QuickRouteFileFormat fileFormat, bool querySaveDocument);
    void populateSessionList();
    void saveDocument();
    void saveDocumentShowDialog();
    void saveDocumentWithFileName(const QString& fileName);
    int querySaveDocument();  // QMessageBox::Yes / No / Cancel
    void exportImage();
    void exportGpx();
    void exportKmz();
    void exportRouteData();
    std::shared_ptr<exporters::ColorRangeProperties> getCurrentColorRangeProperties() const;
    void openInGoogleEarth(const QString& documentFileName, std::optional<WaypointAttribute> colorCodingAttribute,
                           std::optional<WaypointAttribute> secondaryColorCodingAttribute,
                           const std::shared_ptr<exporters::ColorRangeProperties>& colorRangeProperties);
    void openInGoogleEarth(const DocumentPtr& document, std::optional<WaypointAttribute> colorCodingAttribute,
                           std::optional<WaypointAttribute> secondaryColorCodingAttribute,
                           std::shared_ptr<exporters::ColorRangeProperties> colorRangeProperties);
    void openMultipleFilesInGoogleEarth();
    void openKmzInGoogleEarth(const QByteArray& kmz);
    void undo();
    void redo();
    void changeStartTime();
    void addActionToUndoStack(const actions::IActionPtr& action);
    QIcon createRouteLineMaskColorImage(const QColor& maskColor) const;
    void calculateLapInfo();
    void setLapGridHeaders();
    void sortLapGrid();
    int selectedLapRow() const;
    void selectLapRow(int row);
    std::optional<double> parseColorRangeValue(const QString& text) const;
    QString formatColorRangeValue(std::optional<double> value) const;
    void showGradientEditor();
    void updateZoom();
    void resetMomentaneousInfo();
    void createLapHistogram();
    void validateAndFormatLapHistogramBinWidthValue();
    void drawLapHistogram();
    void exportLapHistogramImage();
    void createLineGraph();
    void drawLineGraph();
    void validateAndFormatSmoothingIntervalLengthValue();
    void validateAndFormatCircleTimeRadiusValue();
    void resetActionStacks();
    void updateRecentDocumentsListInMenu();
    void updateAfterUndoRedo(const actions::IActionPtr& action);
    void updateAfterAction(const actions::IActionPtr& action);
    void handleMouseHover(const OptPL& pl, bool showMarker);
    void calculateMomentaneousInfoLabelRectangles();
    void updateMomentaneousInfo(const OptPL& pl);
    void performFullRedraw();
    void alphaAdjustSelectedLap();
    void performColorRangeIntervalAutoAdjustment();
    void beginWork();
    void endWork();
    QString getLapsInfoAsText() const;
    void toggleRightPanel(bool visible);
    void toggleBottomPanel(bool visible);
    void updateColorRangeInterval(WaypointAttribute attribute, double minValue, double maxValue, bool setSlidersToMinAndMax);
    void handleAction(const actions::IActionPtr& action);
    void openInGoogleEarthFromCommandLine(const QString& fileName);
    void handleDroppedFiles(const QMimeData* data);
    void showHelp();
    void selectUICulture();
    void showExceptionMessageBox(const std::exception& e, const QString& title);
    void showExceptionMessageBox(const QString& message, const std::exception& e, const QString& title);
    RouteLineSettingsPtr currentRouteLineSettings() const;
    numeric::ScaleCreatorBasePtr createScaleCreatorLikeSlider(double min, double max, int maxNoOfMarkers) const;
    QString fileNameProposalBase() const;
    // Shows a file dialog with a .NET-style filter; returns the file name (empty if cancelled) and the 1-based filter index.
    QString showFileDialog(bool save, const QString& title, const QString& netFilter, const QString& directory,
                           const QString& fileName, int* filterIndex);
    QString initialFolder(int fileDialogType) const;
    void setInitialFolder(int fileDialogType, const QString& fileName);

    // Event handlers
    void canvasDocumentChanged();
    void canvasRouteMouseHover(const ParameterizedLocation& pl, bool isClose);
    void canvasBeforeZoomChanged();
    void canvasAfterZoomChanged();
    void canvasCurrentSessionChanged();
    void lapsSelectionChanged();
    void lapsContextMenu(const QPoint& pos);
    void lapsHeaderClicked(int column);
    void sessionsCurrentRowChanged(int row);
    void sessionsItemChanged(QListWidgetItem* item);
    void lineGraphMouseHover(const OptPL& pl, bool isClose);
    void lineGraphMouseDown(const OptPL& pl, bool isClose);
    void momentaneousInfoContextMenu(const QPoint& pos);
    void selectLapInfoColumns();
    void selectMomentaneousInfoProperties();
    void colorCodingAttributesChanged();
    void colorRangeStartValueLeave();
    void colorRangeEndValueLeave();
    void colorRangeIntervalSliderStartValueChanging();
    void colorRangeIntervalSliderEndValueChanging();
    void colorRangeIntervalSliderStartValueChanged();
    void colorRangeIntervalSliderEndValueChanged();
    void gradientAlphaAdjustmentValueChanged();
    void gradientAlphaAdjustmentReleased();
    void routeLineMaskColorButtonClick();
    void colorRangeIntervalButtonClick();
    void routeLineMaskVisibleChanged();
    void routeLineWidthChanged();
    void routeLineMaskWidthChanged();
    void setMouseTool(Canvas::MouseTool tool);
    void spanLapDetailRows();
    void setRouteStyleExpanded(bool expanded);

    ApplicationSettingsPtr applicationSettings_;
    std::shared_ptr<rp::RoutePropertyCacheManager> cacheManager_;

    // Widgets
    Canvas* canvas_ = nullptr;
    // Header bar and map overlays (FastRoute layout)
    QWidget* header_ = nullptr;
    QWidget* wordmark_ = nullptr;
    QMenuBar* menuBar_ = nullptr;
    QToolBar* toolGroup_ = nullptr;
    QToolBar* viewBar_ = nullptr;
    QToolButton* exportButton_ = nullptr;
    QFrame* canvasContainer_ = nullptr;
    QMenu* recentDocumentsMenu_ = nullptr;
    QFrame* zoomGroup_ = nullptr;
    QToolButton* settingsButton_ = nullptr;
    QToolButton* lapColumnsButton_ = nullptr;
    QToolButton* monochromeColorButton_ = nullptr;
    std::vector<QWidget*> colorCodingOnlyWidgets_;
    static constexpr int kDefaultGraphHeight = 120;
    QToolButton* zoomInButton_ = nullptr;
    QToolButton* zoomOutButton_ = nullptr;
    QToolButton* zoomFitButton_ = nullptr;
    QWidget* emptyState_ = nullptr;
    QPushButton* emptyNewButton_ = nullptr;
    QPushButton* emptyOpenButton_ = nullptr;
    QPushButton* emptyAddEventButton_ = nullptr;
    QFrame* routeStyleCard_ = nullptr;
    QToolButton* routeStyleToggle_ = nullptr;
    QToolButton* routeStyleChevron_ = nullptr;
    QWidget* routeStyleBody_ = nullptr;
    QLabel* colorCodingAttributesLabel_ = nullptr;
    QLabel* gradientAlphaAdjustmentLabel_ = nullptr;
    QLabel* sessionsLabel_ = nullptr;
    QLabel* distributionLabel_ = nullptr;
    QSplitter* verticalSplitter_ = nullptr;
    QSplitter* horizontalSplitter_ = nullptr;
    QWidget* rightPanel_ = nullptr;
    QSplitter* rightSplitter_ = nullptr;
    QWidget* sessionPanel_ = nullptr;
    QListWidget* sessions_ = nullptr;
    QWidget* lapGridPanel_ = nullptr;
    QLabel* lapsLabel_ = nullptr;
    QTreeView* laps_ = nullptr;
    LapGridModel* lapModel_ = nullptr;
    QWidget* lapHistogramContainerPanel_ = nullptr;
    LapHistogramPanel* lapHistogramPanel_ = nullptr;
    QToolBar* lapHistogramToolstrip_ = nullptr;
    QAction* exportLapHistogramImage_ = nullptr;
    QAction* lapHistogramToolstripSeparator1_ = nullptr;
    QLabel* lapHistogramBinWidthLabel_ = nullptr;
    QLineEdit* lapHistogramBinWidth_ = nullptr;
    QWidget* bottomPanel_ = nullptr;
    LineGraphControl* lineGraph_ = nullptr;
    MomentaneousInfoPanel* momentaneousInfoPanel_ = nullptr;

    QToolBar* toolStrip_ = nullptr;
    QComboBox* colorCodingAttributes_ = nullptr;
    QLineEdit* colorRangeStartValue_ = nullptr;
    ColorRangeIntervalSlider* colorRangeIntervalSlider_ = nullptr;
    QLineEdit* colorRangeEndValue_ = nullptr;
    QAction* colorRangeIntervalButton_ = nullptr;
    QAction* toolStripAutoAdjustColorRangeInterval_ = nullptr;
    QSlider* gradientAlphaAdjustment_ = nullptr;
    QLabel* routeLineWidthLabel_ = nullptr;
    QDoubleSpinBox* routeLineWidth_ = nullptr;
    QAction* routeLineMaskVisible_ = nullptr;
    QDoubleSpinBox* routeLineMaskWidth_ = nullptr;
    QAction* routeLineMaskColorButton_ = nullptr;
    QLabel* secondaryColorCodingAttributeLabel_ = nullptr;
    QComboBox* secondaryColorCodingAttributes_ = nullptr;
    QLabel* smoothingIntervalLengthLabel_ = nullptr;
    QLineEdit* smoothingIntervalLength_ = nullptr;
    QLabel* circleTimeRadiusLabel_ = nullptr;
    QLineEdit* circleTimeRadius_ = nullptr;
    std::vector<QAction*> routeAppearanceWidgetActions_;

    QAction* toolStripNew_ = nullptr;
    QAction* toolStripOpen_ = nullptr;
    QAction* toolStripSave_ = nullptr;
    QAction* toolStripUndo_ = nullptr;
    QAction* toolStripRedo_ = nullptr;
    QComboBox* toolStripZoom_ = nullptr;
    QAction* toolStripToolPointer_ = nullptr;
    QAction* toolStripToolAdjustRoute_ = nullptr;
    QAction* toolStripToolLap_ = nullptr;
    QAction* toolStripToolCut_ = nullptr;
    QAction* toolStripToolZoomIn_ = nullptr;
    QAction* toolStripToolZoomOut_ = nullptr;
    QAction* tstSeparator4_ = nullptr;
    QAction* toolStripOpenInGoogleEarth_ = nullptr;
    QAction* tstToolsSeparator_ = nullptr;
    QAction* toolStripRightPanelVisible_ = nullptr;
    QAction* toolStripBottomPanelVisible_ = nullptr;

    QMenu* menuFile_ = nullptr;
    QMenu* menuFileExport_ = nullptr;
    QMenu* menuEdit_ = nullptr;
    QMenu* menuView_ = nullptr;
    QMenu* menuTools_ = nullptr;
    QMenu* menuSettings_ = nullptr;
    QMenu* menuHelp_ = nullptr;
    QAction* menuFileNew_ = nullptr;
    QAction* menuFileAddEvent_ = nullptr;  // FastRoute
    QAction* editEvent_ = nullptr;         // FastRoute
    QAction* uploadEvent_ = nullptr;      // FastRoute
    QAction* manipulateMap_ = nullptr;
    QAction* menuFileOpen_ = nullptr;
    QAction* menuFileSave_ = nullptr;
    QAction* menuFileSaveAs_ = nullptr;
    QAction* menuFileExportImage_ = nullptr;
    QAction* menuFileExportGPX_ = nullptr;
    QAction* menuFileExportKMZ_ = nullptr;
    QAction* menuFileExportRouteData_ = nullptr;
    QAction* menuFileImportSessions_ = nullptr;
    QAction* menuFileRecentDocumentsSeparator_ = nullptr;
    QAction* menuFileSeparator1_ = nullptr;
    QAction* menuFileExit_ = nullptr;
    QAction* menuEditUndo_ = nullptr;
    QAction* menuEditRedo_ = nullptr;
    QAction* menuEditSeparator1_ = nullptr;
    QAction* menuEditChangeStartTime_ = nullptr;
    QAction* menuViewRightPanelVisible_ = nullptr;
    QAction* menuViewBottomPanelVisible_ = nullptr;
    QAction* menuToolsOpenInGoogleEarth_ = nullptr;
    QAction* menuToolsOpenMultipleFilesInGoogleEarth_ = nullptr;
    QAction* menuSettingsLanguage_ = nullptr;
    QAction* menuSettingsDatabase_ = nullptr;  // FastRoute
    QAction* menuHelpHelp_ = nullptr;
    QAction* menuHelpWhatsNew_ = nullptr;       // FastRoute
    QAction* menuHelpReportProblem_ = nullptr;  // FastRoute
    QAction* menuHelpAbout_ = nullptr;
    QAction* menuHelpCheckForUpdates_ = nullptr;  // FastRoute
    QToolButton* helpButton_ = nullptr;
    UpdateChecker* updateChecker_ = nullptr;
    std::vector<QAction*> recentDocumentActions_;

    // State
    QString untitledDocumentFileNameProposal_;
    // FastRoute: where the first Save of a new database event goes, without asking; empty for other documents.
    QString databaseDocumentFileName_;
    // FastRoute: names of the files a new document was made from; empty for opened documents.
    QString mapSourceName_;
    QString routeSourceName_;
    QString mapSourceFolder_;  // the first Save starts here; empty if the map is not a local file
    bool documentChanged_ = false;
    ColorfulHistogramPtr lapHistogram_;
    std::vector<LapInfoPtr> lapInfoList_;
    std::vector<std::pair<QString, QRect>> momentaneousInfoLabelRectangles_;
    int updatingUINowCounter_ = 0;
    bool startingUpNow_ = true;
    bool updatingZoomNow_ = false;
    bool openingDocumentNow_ = false;
    std::vector<actions::IActionPtr> undoStack_;
    std::vector<actions::IActionPtr> redoStack_;
    int workLevel_ = 0;
    int lapSortOrderColumnIndex_ = 0;
    SortOrder lapSortOrder_ = SortOrder::Ascending;
    int lapIndexToDelete_ = 0;
};

}  // namespace fr::ui
