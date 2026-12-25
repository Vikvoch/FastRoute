// FastRoute: settings of the event database (no counterpart in QuickRoute): the folder, the registration number to
// find results in ORIS with, and the website events are uploaded to.
#pragma once

#include "core/Fwd.h"

#include <QDialog>

class QLabel;
class QLineEdit;
class QPushButton;

namespace fr::ui {

class DatabaseClient;

class DatabaseSettingsForm : public QDialog {
    Q_OBJECT
public:
    explicit DatabaseSettingsForm(const ApplicationSettingsPtr& applicationSettings, QWidget* parent = nullptr);

private:
    void test();
    void save();

    ApplicationSettingsPtr applicationSettings_;
    DatabaseClient* client_ = nullptr;
    QLineEdit* folder_ = nullptr;
    QLineEdit* registration_ = nullptr;
    QLineEdit* address_ = nullptr;
    QLineEdit* token_ = nullptr;
    QPushButton* test_ = nullptr;
    QLabel* status_ = nullptr;
};

}  // namespace fr::ui
