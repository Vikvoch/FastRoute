#include "core/actions/MoveHandleAction.h"

#include "core/Handle.h"
#include "core/Session.h"

namespace fr::actions {

MoveHandleAction::MoveHandleAction(const HandlePtr& handle, const SessionPtr& session, const PointD& oldLocation)
    : handle_(handle), session_(session), oldLocation_(oldLocation), newLocation_(handle->location()) {}

void MoveHandleAction::execute() {
    handle_->setLocation(newLocation_);
    session_->updateHandle(handle_);
}

void MoveHandleAction::undo() {
    handle_->setLocation(oldLocation_);
    session_->updateHandle(handle_);
}

}  // namespace fr::actions
