#include "core/actions/AddHandleAction.h"

#include "core/Session.h"
#include "core/actions/DeleteHandleAction.h"

namespace fr::actions {

void AddHandleAction::execute() {
    if (!session_->containsHandle(handle_)) session_->addHandle(handle_);
    session_->updateHandle(handle_);
}

void AddHandleAction::undo() {
    DeleteHandleAction deleteHandleAction(handle_, session_);
    deleteHandleAction.execute();
}

}  // namespace fr::actions
