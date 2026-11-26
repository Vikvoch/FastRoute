// Port of QuickRoute.UI.Forms.OpenMultipleFilesInGoogleEarthDialog.
// (The implementation is compiled only when core/exporters/KmlMultipleFileExporterProperties.h exists.)
#pragma once

#include <QDialog>
#include <QString>

#include <memory>
#include <vector>

// Needs fr::exporters::KmlMultipleFileExporterProperties (exporters module).
#if __has_include("core/exporters/KmlMultipleFileExporterProperties.h")
#define FR_UI_HAVE_OPEN_MULTIPLE_FILES_IN_GOOGLE_EARTH 1

class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;

namespace fr::exporters {
class KmlMultipleFileExporterProperties;
}

namespace fr::ui {

class FileSelectorControl;

class OpenMultipleFilesInGoogleEarthDialog : public QDialog {
    Q_OBJECT

public:
    using PropertiesPtr = std::shared_ptr<exporters::KmlMultipleFileExporterProperties>;

    explicit OpenMultipleFilesInGoogleEarthDialog(QWidget* parent = nullptr);
    OpenMultipleFilesInGoogleEarthDialog(const std::vector<QString>& initialFileNames, const PropertiesPtr& multipleFileProperties,
                                         QWidget* parent = nullptr);

    std::vector<QString> fileNames() const;
    PropertiesPtr multipleFileProperties() const { return getPropertiesFromControls(); }

    FileSelectorControl* fileSelector() const { return fileSelector_; }
    bool okEnabled() const;

private:
    void initializeComponent();
    void updateUI();
    PropertiesPtr getPropertiesFromControls() const;
    void setPropertiesToControls(const exporters::KmlMultipleFileExporterProperties& p);

    PropertiesPtr originalMultipleFileProperties_;
    bool updatingUINow_ = false;

    QLabel* uiInformation_ = nullptr;
    QLabel* filesLabel_ = nullptr;
    FileSelectorControl* fileSelector_ = nullptr;
    QCheckBox* includeRoutes_ = nullptr;
    QCheckBox* includeReplay_ = nullptr;
    QLabel* replayTimeIntervalLabel_ = nullptr;
    QComboBox* replayTimeInterval_ = nullptr;
    QLabel* massStartLabel_ = nullptr;
    QCheckBox* massStart_ = nullptr;
    QLabel* replayRestartAfterEachLapLabel_ = nullptr;
    QCheckBox* replayRestartAfterEachLap_ = nullptr;
    QLabel* replayTailsVisibleLabel_ = nullptr;
    QCheckBox* replayTailsVisible_ = nullptr;
    QLabel* replayTailDurationLabel_ = nullptr;
    QComboBox* replayTailDuration_ = nullptr;
    QPushButton* ok_ = nullptr;
    QPushButton* cancel_ = nullptr;
};

}  // namespace fr::ui

#endif  // __has_include
