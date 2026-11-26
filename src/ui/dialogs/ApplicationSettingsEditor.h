// Port of QuickRoute.UI.Forms.ApplicationSettingsEditor (a PropertyGrid over ApplicationSettings).
//
// FastRoute: Qt has no PropertyGrid; this shows the settings as an alphabetically sorted name/value table in which
// the scalar properties are editable (changes are applied to the object immediately, like the PropertyGrid) and
// collections are shown read-only.
#pragma once

#include "core/Fwd.h"

#include <QDialog>

#include <functional>
#include <vector>

class QTableWidget;
class QTableWidgetItem;

namespace fr::ui {

class ApplicationSettingsEditor : public QDialog {
    Q_OBJECT
public:
    explicit ApplicationSettingsEditor(QWidget* parent = nullptr);

    const ApplicationSettingsPtr& applicationSettings() const { return applicationSettings_; }
    void setApplicationSettings(const ApplicationSettingsPtr& value);

private:
    struct Property {
        QString name;
        std::function<QVariant()> get;
        std::function<bool(const QVariant&)> set;  // null for read-only; returns false if the value is invalid
    };
    void populate();
    void itemChanged(QTableWidgetItem* item);

    ApplicationSettingsPtr applicationSettings_;
    std::vector<Property> properties_;
    QTableWidget* propertyGrid_ = nullptr;
    bool populating_ = false;
};

}  // namespace fr::ui
