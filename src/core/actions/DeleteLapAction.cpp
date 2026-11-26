#include "core/actions/DeleteLapAction.h"

#include "core/LapCollection.h"
#include "core/Session.h"

namespace fr::actions {

void DeleteLapAction::execute() {
    session_->laps()->remove(lap_);
    session_->setLapTimesToRoute();
}

void DeleteLapAction::undo() {
    session_->laps()->add(lap_);
    session_->setLapTimesToRoute();
}

}  // namespace fr::actions
