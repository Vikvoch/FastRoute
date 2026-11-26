#include "ui/dialogs/OpenMultipleFilesInGoogleEarthDialog.h"

#if __has_include("core/exporters/KmlMultipleFileExporterProperties.h")

#include "core/Strings.h"
#include "core/exporters/KmlMultipleFileExporterProperties.h"
#include "core/exporters/KmlReplayTail.h"
#include "ui/widgets/FileSelectorControl.h"

#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMouseEvent>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>

namespace fr::ui {

using exporters::KmlMultipleFileExporterProperties;
using exporters::KmlReplayTail;

namespace {

// A label that toggles a check box when clicked (the original wired Label.Click handlers).
class ClickableLabel : public QLabel {
public:
    ClickableLabel(const QString& text, QCheckBox* target, QWidget* parent) : QLabel(text, parent), target_(target) { setBuddy(target); }

protected:
    void mouseReleaseEvent(QMouseEvent* e) override {
        if (e->button() == Qt::LeftButton && isEnabled() && target_) target_->toggle();
        QLabel::mouseReleaseEvent(e);
    }

private:
    QCheckBox* target_;
};

QString formatSeconds(double seconds) { return QLocale().toString(seconds, 'g', 15); }

bool tryParseDouble(const QString& text, double& result) {
    bool ok = false;
    result = QLocale().toDouble(text.trimmed(), &ok);
    if (!ok) result = QLocale::c().toDouble(text.trimmed(), &ok);
    return ok;
}

}  // namespace

OpenMultipleFilesInGoogleEarthDialog::OpenMultipleFilesInGoogleEarthDialog(QWidget* parent) : QDialog(parent) {
    initializeComponent();
    originalMultipleFileProperties_ = std::make_shared<KmlMultipleFileExporterProperties>();
}

OpenMultipleFilesInGoogleEarthDialog::OpenMultipleFilesInGoogleEarthDialog(const std::vector<QString>& initialFileNames,
                                                                           const PropertiesPtr& multipleFileProperties, QWidget* parent)
    : OpenMultipleFilesInGoogleEarthDialog(parent) {
    updatingUINow_ = true;
    fileSelector_->setFileDialogTitle(Strings::AddFiles());
    fileSelector_->setFileDialogFilter(Strings::FileFilter_AllQuickRouteFiles() + "|" + Strings::FileFilter_QuickRouteFiles() + "|" +
                                       Strings::FileFilter_QuickRoute10Files() + "|" + Strings::FileFilter_JpegFilesExportedFromQuickRoute());
    fileSelector_->setFileDialogFilterIndex(1);
    fileSelector_->addFiles(initialFileNames);
    originalMultipleFileProperties_ = multipleFileProperties ? std::static_pointer_cast<KmlMultipleFileExporterProperties>(multipleFileProperties->clone())
                                                             : std::make_shared<KmlMultipleFileExporterProperties>();
    setPropertiesToControls(*originalMultipleFileProperties_);
    updatingUINow_ = false;
    updateUI();
}

void OpenMultipleFilesInGoogleEarthDialog::initializeComponent() {
    setWindowTitle(tr("Open multiple QuickRoute files in Google Earth"));
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);

    uiInformation_ = new QLabel(
        tr("Add the QuickRoute files that contain the desired routes. The map of the first file will be used as the background map. "
           "Supported file formats include qrt files and jpeg files exported from QuickRoute 2.3 and later."),
        this);
    uiInformation_->setWordWrap(true);
    uiInformation_->setFrameShape(QFrame::Box);
    uiInformation_->setMargin(4);
    uiInformation_->setAutoFillBackground(true);
    {
        QPalette pal = uiInformation_->palette();
        pal.setColor(QPalette::Window, pal.color(QPalette::ToolTipBase));
        pal.setColor(QPalette::WindowText, pal.color(QPalette::ToolTipText));
        uiInformation_->setPalette(pal);
    }
    filesLabel_ = new QLabel(tr("&Files"), this);
    fileSelector_ = new FileSelectorControl(this);
    fileSelector_->setAllowUrlAdding(true);
    filesLabel_->setBuddy(fileSelector_);

    auto* routesGroupBox = new QGroupBox(tr("Routes"), this);
    includeRoutes_ = new QCheckBox(tr("Include ro&utes"), routesGroupBox);
    auto* routesLayout = new QVBoxLayout(routesGroupBox);
    routesLayout->setContentsMargins(11, 6, 6, 9);
    routesLayout->addWidget(includeRoutes_);

    auto* replayGroupBox = new QGroupBox(tr("Replay"), this);
    includeReplay_ = new QCheckBox(tr("Include repla&y"), replayGroupBox);
    replayTimeInterval_ = new QComboBox(replayGroupBox);
    replayTimeInterval_->setEditable(true);
    replayTimeInterval_->setInsertPolicy(QComboBox::NoInsert);
    replayTimeInterval_->addItems({"1", "2", "5", "10", "15", "30", "60"});
    replayTimeIntervalLabel_ = new QLabel(tr("Time &interval in seconds"), replayGroupBox);
    replayTimeIntervalLabel_->setBuddy(replayTimeInterval_);
    massStart_ = new QCheckBox(replayGroupBox);
    massStartLabel_ = new ClickableLabel(tr("Simulate &mass start"), massStart_, replayGroupBox);
    replayRestartAfterEachLap_ = new QCheckBox(replayGroupBox);
    replayRestartAfterEachLapLabel_ = new ClickableLabel(tr("Restart after eac&h lap"), replayRestartAfterEachLap_, replayGroupBox);
    replayTailsVisible_ = new QCheckBox(replayGroupBox);
    replayTailsVisibleLabel_ = new ClickableLabel(tr("Show &tails"), replayTailsVisible_, replayGroupBox);
    replayTailDuration_ = new QComboBox(replayGroupBox);
    replayTailDuration_->setEditable(true);
    replayTailDuration_->setInsertPolicy(QComboBox::NoInsert);
    replayTailDuration_->addItems({"30", "60", "120", "180", "240", "300", "600", tr("infinite")});
    replayTailDurationLabel_ = new QLabel(tr("Tail &duration time in seconds"), replayGroupBox);
    replayTailDurationLabel_->setBuddy(replayTailDuration_);

    auto* table = new QGridLayout;
    table->setContentsMargins(13, 0, 0, 0);
    table->setHorizontalSpacing(6);
    table->addWidget(replayTimeIntervalLabel_, 0, 0);
    table->addWidget(replayTimeInterval_, 0, 1);
    table->addWidget(massStartLabel_, 1, 0);
    table->addWidget(massStart_, 1, 1);
    table->addWidget(replayRestartAfterEachLapLabel_, 2, 0);
    table->addWidget(replayRestartAfterEachLap_, 2, 1);
    table->addWidget(replayTailsVisibleLabel_, 3, 0);
    table->addWidget(replayTailsVisible_, 3, 1);
    table->addWidget(replayTailDurationLabel_, 4, 0);
    table->addWidget(replayTailDuration_, 4, 1);
    table->setColumnStretch(1, 1);
    auto* replayLayout = new QVBoxLayout(replayGroupBox);
    replayLayout->setContentsMargins(11, 6, 6, 6);
    replayLayout->addWidget(includeReplay_);
    replayLayout->addLayout(table);

    ok_ = new QPushButton(tr("OK"), this);
    ok_->setDefault(true);
    ok_->setEnabled(false);
    cancel_ = new QPushButton(tr("Cancel"), this);
    auto* buttons = new QHBoxLayout;
    buttons->addStretch();
    buttons->addWidget(ok_);
    buttons->addWidget(cancel_);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 9, 12, 12);
    layout->addWidget(uiInformation_);
    layout->addSpacing(6);
    layout->addWidget(filesLabel_);
    layout->addWidget(fileSelector_, 1);
    layout->addWidget(routesGroupBox);
    layout->addWidget(replayGroupBox);
    layout->addLayout(buttons);

    connect(ok_, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancel_, &QPushButton::clicked, this, &QDialog::reject);
    connect(massStart_, &QCheckBox::toggled, this, [this] { updateUI(); });
    connect(replayTailsVisible_, &QCheckBox::toggled, this, [this] { updateUI(); });
    // Leave events of the editable combo boxes.
    connect(replayTailDuration_->lineEdit(), &QLineEdit::editingFinished, this, [this] { updateUI(); });
    connect(replayTimeInterval_->lineEdit(), &QLineEdit::editingFinished, this, [this] { updateUI(); });
    connect(replayTailDuration_, &QComboBox::activated, this, [this] { updateUI(); });
    connect(replayTimeInterval_, &QComboBox::activated, this, [this] { updateUI(); });
    connect(fileSelector_, &FileSelectorControl::filesChanged, this, [this] { updateUI(); });
    connect(includeReplay_, &QCheckBox::toggled, this, [this] {
        if (!includeRoutes_->isChecked() && !includeReplay_->isChecked()) includeReplay_->setChecked(true);
        updateUI();
    });
    connect(includeRoutes_, &QCheckBox::toggled, this, [this] {
        if (!includeRoutes_->isChecked() && !includeReplay_->isChecked()) includeRoutes_->setChecked(true);
        updateUI();
    });

    setMinimumSize(492, 470);
    resize(492, 515);
}

std::vector<QString> OpenMultipleFilesInGoogleEarthDialog::fileNames() const { return fileSelector_->fileNames(); }

bool OpenMultipleFilesInGoogleEarthDialog::okEnabled() const { return ok_->isEnabled(); }

void OpenMultipleFilesInGoogleEarthDialog::updateUI() {
    if (updatingUINow_) return;
    const bool replay = includeReplay_->isChecked();
    massStartLabel_->setEnabled(replay);
    massStart_->setEnabled(replay);
    replayTailsVisibleLabel_->setEnabled(replay);
    replayTailsVisible_->setEnabled(replay);
    replayTimeIntervalLabel_->setEnabled(replay);
    replayTimeInterval_->setEnabled(replay);
    replayTailDurationLabel_->setEnabled(replay && replayTailsVisible_->isChecked());
    replayTailDuration_->setEnabled(replay && replayTailsVisible_->isChecked());
    replayRestartAfterEachLap_->setEnabled(replay && massStart_->isChecked());
    replayRestartAfterEachLapLabel_->setEnabled(replay && massStart_->isChecked());
    ok_->setEnabled(!fileSelector_->fileNames().empty());

    PropertiesPtr p = getPropertiesFromControls();
    if (p->replayTimeInterval().totalSeconds() <= 0.0) p->setReplayTimeInterval(originalMultipleFileProperties_->replayTimeInterval());
    if (p->routeLineWidth() <= 0.0 || p->routeLineWidth() > 100.0) p->setRouteLineWidth(originalMultipleFileProperties_->routeLineWidth());
    setPropertiesToControls(*p);
}

OpenMultipleFilesInGoogleEarthDialog::PropertiesPtr OpenMultipleFilesInGoogleEarthDialog::getPropertiesFromControls() const {
    auto p = std::make_shared<KmlMultipleFileExporterProperties>();
    p->setIncludeRoutes(includeRoutes_->isChecked());
    p->setIncludeReplay(includeReplay_->isChecked());
    p->setMassStart(massStart_->isChecked());
    std::vector<std::shared_ptr<KmlReplayTail>> tails;
    if (replayTailsVisible_->isChecked()) {
        auto tail = std::make_shared<KmlReplayTail>();
        tail->setStartVisible(TimeSpan(0));
        double result = 0.0;
        if (tryParseDouble(replayTailDuration_->currentText(), result)) {
            result = std::max(0.1, std::min(3600.0, result));
            tail->setEndVisible(TimeSpan(static_cast<int64_t>(result * 10000000.0)));
        } else {
            tail->setEndVisible(std::nullopt);
        }
        tails.push_back(tail);
    }
    p->setReplayTails(tails);
    double interval = 0.0;
    if (tryParseDouble(replayTimeInterval_->currentText(), interval)) {
        interval = std::max(0.1, std::min(3600.0, interval));
        p->setReplayTimeInterval(TimeSpan(static_cast<int64_t>(interval * 10000000.0)));
    } else {
        p->setReplayTimeInterval(originalMultipleFileProperties_->replayTimeInterval());
    }
    p->setReplayRestartAfterEachLap(replayRestartAfterEachLap_->isChecked());
    const auto& originalColors = originalMultipleFileProperties_->colors();
    const double alpha = !originalColors.empty() ? originalColors[0].alpha() / 255.0 : 1.0;
    auto& colors = p->colors();
    // FastRoute: bounded by the new list's size (the original indexed it with the original list's count).
    for (size_t i = 0; i < originalColors.size() && i < colors.size(); i++) {
        colors[i] = colorFromArgb(static_cast<int>(255.0 * alpha), colors[i]);
    }
    p->setRouteLineWidth(originalMultipleFileProperties_->routeLineWidth());
    return p;
}

void OpenMultipleFilesInGoogleEarthDialog::setPropertiesToControls(const KmlMultipleFileExporterProperties& p) {
    updatingUINow_ = true;
    includeRoutes_->setChecked(p.includeRoutes());
    includeReplay_->setChecked(p.includeReplay());
    massStart_->setChecked(p.massStart());
    replayTailsVisible_->setChecked(p.hasReplayTails());
    if (p.hasReplayTails()) {
        const auto& end = p.replayTails()[0]->endVisible();
        replayTailDuration_->setEditText(end ? formatSeconds(end->totalSeconds()) : Strings::Infinite());
    }
    replayTimeInterval_->setEditText(formatSeconds(p.replayTimeInterval().totalSeconds()));
    replayRestartAfterEachLap_->setChecked(p.replayRestartAfterEachLap());
    updatingUINow_ = false;
}

}  // namespace fr::ui

#endif
