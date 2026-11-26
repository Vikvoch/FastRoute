// Port of QuickRoute.UI.Forms.AddSessionsForm ("Add routes"): imports more routes (sessions) into a document.
// After exec() == Accepted the caller sets document->setSessions(form.sessions()).
// Util.ApplicationSettings (a global in the original) is passed to the constructor (may be null).
#pragma once

#include "core/Fwd.h"
#include "core/importers/ImportersFwd.h"

#include <QDialog>

#include <vector>

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QRadioButton;
class QTableWidget;

namespace fr::ui {

class AddSessionsForm : public QDialog {
    Q_OBJECT

public:
    explicit AddSessionsForm(const DocumentPtr& document, const ApplicationSettingsPtr& applicationSettings = nullptr,
                             QWidget* parent = nullptr);

    const SessionCollectionPtr& sessions() const { return sessions_; }
    void setSessions(const SessionCollectionPtr& v) { sessions_ = v; }
    const DocumentPtr& document() const { return document_; }
    void setDocument(const DocumentPtr& v) { document_ = v; }

    // Programmatic access (tests).
    QString routeFileName() const;
    void setRouteFileName(const QString& fileName);
    bool routeFromFile() const;
    void setRouteFromFile(bool fromFile);
    int sessionGridRowCount() const;
    // C# Import() (the "Add route" button).
    void import();

private:
    void initializeComponent();
    void routeFileNameBrowseClick();
    void updateUI();
    bool searchForGPSDevices();
    void updateRouteFileFormat();
    void updateSessionGrid();

    DocumentPtr document_;
    SessionCollectionPtr sessions_;
    ApplicationSettingsPtr applicationSettings_;
    std::vector<importers::RouteFileFormatPtr> supportedRouteFileFormats_;
    std::vector<importers::GPSDevicePtr> supportedGPSDevices_;
    std::vector<importers::GPSDevicePtr> listedGPSDevices_;

    QRadioButton* routeFromGpsDevice_ = nullptr;
    QRadioButton* routeFromFile_ = nullptr;
    QComboBox* routeGpsDevice_ = nullptr;
    QLineEdit* routeFileName_ = nullptr;
    QPushButton* routeFileNameBrowse_ = nullptr;
    QLabel* routeFileFormatLabel_ = nullptr;
    QComboBox* routeFileFormatComboBox_ = nullptr;
    QPushButton* addSessionButton_ = nullptr;
    QTableWidget* sessionGrid_ = nullptr;
    QPushButton* ok_ = nullptr;
    QPushButton* cancel_ = nullptr;
};

}  // namespace fr::ui
