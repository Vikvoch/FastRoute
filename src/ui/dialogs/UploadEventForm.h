// FastRoute: "Upload to the website" (no counterpart in QuickRoute): sends the open event to the event database
// website and shows the progress.
#pragma once

#include "core/Fwd.h"
#include "core/exporters/DatabaseExporter.h"

#include <QDialog>

#include <vector>


class QCheckBox;
class QLabel;
class QProgressBar;
class QPushButton;


namespace fr::ui {

class DatabaseClient;

class UploadEventForm : public QDialog {
    Q_OBJECT
public:
    // `folder` is the event's folder, with an event.json.
    UploadEventForm(const ApplicationSettingsPtr& applicationSettings, const std::vector<exporters::DatabaseExporter::MapSource>& maps,
                    const QString& folder, QWidget* parent = nullptr);

private:
    void start();
    void showStatus(const QString& text, bool finished);

    ApplicationSettingsPtr applicationSettings_;
    std::vector<exporters::DatabaseExporter::MapSource> maps_;
    QString folder_;
    QString eventId_;
    DatabaseClient* client_ = nullptr;
    QCheckBox* overwrite_ = nullptr;
    QProgressBar* progress_ = nullptr;
    QLabel* status_ = nullptr;
    QPushButton* upload_ = nullptr;
    QPushButton* close_ = nullptr;
};

}  // namespace fr::ui
