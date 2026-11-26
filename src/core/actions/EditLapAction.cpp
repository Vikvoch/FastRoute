#include "core/actions/EditLapAction.h"

#include "core/Lap.h"
#include "core/Session.h"

namespace fr::actions {

EditLapAction::EditLapAction(const LapPtr& lap, const LapPtr& oldLap, const SessionPtr& session)
    : lap_(lap), session_(session), oldLap_(oldLap), newLap_(lap->clone()) {}

void EditLapAction::execute() {
    lap_->setTime(newLap_->time());
    lap_->setLapType(newLap_->lapType());
    session_->setLapTimesToRoute();
}

void EditLapAction::undo() {
    lap_->setTime(oldLap_->time());
    lap_->setLapType(oldLap_->lapType());
    session_->setLapTimesToRoute();
}

}  // namespace fr::actions
