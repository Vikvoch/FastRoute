#include "core/actions/AddLapAction.h"

#include "core/LapCollection.h"
#include "core/Session.h"

namespace fr::actions {

void AddLapAction::execute() {
    session_->laps()->add(lap_);
    session_->setLapTimesToRoute();
}

void AddLapAction::undo() {
    session_->laps()->remove(lap_);
    session_->setLapTimesToRoute();
}

}  // namespace fr::actions
