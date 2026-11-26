// Port of QuickRoute.UI.Forms.SelectRoutePropertyTypesForm: checked list of route property types that can be
// reordered (lap grid columns, momentaneous info properties).
//
// FastRoute: route property types are identified by their C# class name (fr::SelectableRoutePropertyTypeName,
// the representation used by ApplicationSettings::lapPropertyTypes() / momentaneousInfoPropertyTypes()).
#pragma once

#include "core/ApplicationSettings.h"

#include <QDialog>

class QListWidget;
class QListWidgetItem;
class QPushButton;

namespace fr::ui {


class SelectRoutePropertyTypesForm : public QDialog {
    Q_OBJECT
public:
    explicit SelectRoutePropertyTypesForm(const SelectableRoutePropertyTypeNameCollection& routePropertyTypes, QWidget* parent = nullptr);

    // Items in the current order with their checked state.
    SelectableRoutePropertyTypeNameCollection routePropertyTypes() const;

    // C# SelectableRoutePropertyType.ToString(): Strings.RoutePropertyName_<type> or the type name itself.
    static QString routePropertyTypeDisplayName(const QString& routePropertyTypeName);

    // For tests / programmatic use.
    void setSelectedIndex(int index);
    int selectedIndex() const;
    void moveUp(int index);
    void moveDown(int index);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void updateUI();

    QListWidget* routePropertyTypeCheckboxList_ = nullptr;
    QPushButton* moveUp_ = nullptr;
    QPushButton* moveDown_ = nullptr;
    QPushButton* ok_ = nullptr;
    QPushButton* cancel_ = nullptr;
};

// Makes a QListWidget behave like a CheckedListBox with CheckOnClick: a click anywhere on an item toggles it.
void enableCheckOnClick(QListWidget* list);

}  // namespace fr::ui
