#include "core/actions/DeleteHandleAction.h"

#include "core/Session.h"

#include <algorithm>

namespace fr::actions {

void DeleteHandleAction::execute() {
    const int index = std::max(0, session_->indexOfHandle(handle_) - 1);
    session_->removeHandle(handle_);
    const std::vector<HandlePtr> handles = session_->handles();
    const HandlePtr h = handles.empty() ? nullptr : handles.at(static_cast<size_t>(index));
    session_->updateHandle(h);
}

void DeleteHandleAction::undo() {
    session_->addHandle(handle_);
    session_->updateHandle(handle_);
}

}  // namespace fr::actions
