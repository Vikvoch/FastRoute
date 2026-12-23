// FastRoute: "Event information" (no counterpart in QuickRoute): shows the event of the open document (its
// folder's event.json, or what the route tells), including the names of the map and route files.
#pragma once

#include "core/EventDatabase.h"

#include <QDialog>

namespace fr::ui {

class EventInfoForm : public QDialog {
    Q_OBJECT
public:
    EventInfoForm(const database::EventInfo& event, const QString& folder, QWidget* parent = nullptr);
};

}  // namespace fr::ui
