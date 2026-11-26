// Port of QuickRoute.BusinessEntities.Actions.DeleteHandleAction.
#pragma once

#include "core/Foundation.h"
#include "core/Fwd.h"
#include "core/actions/IAction.h"

namespace fr::actions {

class DeleteHandleAction : public IAction {
public:
    DeleteHandleAction(const HandlePtr& handle, const SessionPtr& session) : handle_(handle), session_(session) {}

    const HandlePtr& handle() const { return handle_; }
    void setHandle(const HandlePtr& v) { handle_ = v; }
    const SessionPtr& session() const { return session_; }
    void setSession(const SessionPtr& v) { session_ = v; }

    void execute() override;
    void undo() override;

private:
    HandlePtr handle_;
    SessionPtr session_;
};

}  // namespace fr::actions
