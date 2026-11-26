#include "core/actions/AddTimeOffsetToSessionAction.h"

#include "core/Session.h"

namespace fr::actions {

void AddTimeOffsetToSessionAction::execute() { session_->addTimeOffset(timeOffset_); }

void AddTimeOffsetToSessionAction::undo() { session_->addTimeOffset(-timeOffset_); }

}  // namespace fr::actions
