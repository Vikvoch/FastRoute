// Port of QuickRoute.UI.Forms.ExportRouteDataDialog ("Export route data": sampling interval + data to include).
//
// FastRoute: the dialog can be used with route property type names (always available) or with
// fr::exporters::ExportRouteDataSettings (when that header exists): settings() then returns a new settings object
// with the same zero time, the entered sampling interval and the checked route property types.
#pragma once

#include "core/ApplicationSettings.h"
#include "core/Foundation.h"

#include <QDialog>

#include <any>
#include <functional>
#include <memory>
#include <vector>

#if __has_include("core/exporters/ExportRouteDataSettings.h")
#include "core/exporters/ExportRouteDataSettings.h"
#define FR_UI_HAVE_EXPORT_ROUTE_DATA_SETTINGS 1
#endif

class QComboBox;
class QLabel;
class QListWidget;
class QPushButton;

namespace fr::ui {

class ExportRouteDataDialog : public QDialog {
    Q_OBJECT
public:
    // Route property types given by C# class name (see ApplicationSettings).
    ExportRouteDataDialog(const SelectableRoutePropertyTypeNameCollection& routePropertyTypes, const TimeSpan& samplingInterval,
                          const DateTime& zeroTime, QWidget* parent = nullptr);

#ifdef FR_UI_HAVE_EXPORT_ROUTE_DATA_SETTINGS
    explicit ExportRouteDataDialog(const std::shared_ptr<fr::exporters::ExportRouteDataSettings>& settings, QWidget* parent = nullptr);
    std::shared_ptr<fr::exporters::ExportRouteDataSettings> settings() const;
#endif

    // Entered sampling interval: (0, 3600] seconds, 1 s when invalid.
    TimeSpan samplingInterval() const;
    const DateTime& zeroTime() const { return zeroTime_; }
    // Only valid when constructed from names.
    SelectableRoutePropertyTypeNameCollection routePropertyTypeNames() const;

    // Checked state of the items in list order.
    std::vector<bool> checkedStates() const;
    void setItemChecked(int index, bool checked);
    int itemCount() const;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void initializeComponent();
    void addItem(const QString& text, bool selected);

    QLabel* label1_ = nullptr;
    QComboBox* samplingIntervalDropdown_ = nullptr;
    QLabel* dataToInclude_ = nullptr;
    QListWidget* routePropertyTypeCheckboxList_ = nullptr;
    QPushButton* ok_ = nullptr;
    QPushButton* cancel_ = nullptr;
    DateTime zeroTime_;
    std::vector<QString> names_;
    std::vector<std::any> originalItems_;  // FastRoute: the settings' SelectableRoutePropertyType items, in list order
};

}  // namespace fr::ui
