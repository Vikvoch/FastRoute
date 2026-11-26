// Port of QuickRoute.BusinessEntities.Actions.MoveHandleAction.
#pragma once

#include "core/Foundation.h"
#include "core/Fwd.h"
#include "core/actions/IAction.h"

namespace fr::actions {

class MoveHandleAction : public IAction {
public:
    // The new location is the handle's current location.
    MoveHandleAction(const HandlePtr& handle, const SessionPtr& session, const PointD& oldLocation);

    const HandlePtr& handle() const { return handle_; }
    void setHandle(const HandlePtr& v) { handle_ = v; }
    const SessionPtr& session() const { return session_; }
    void setSession(const SessionPtr& v) { session_ = v; }
    const PointD& oldLocation() const { return oldLocation_; }
    void setOldLocation(const PointD& v) { oldLocation_ = v; }
    const PointD& newLocation() const { return newLocation_; }
    void setNewLocation(const PointD& v) { newLocation_ = v; }

    void execute() override;
    void undo() override;

private:
    HandlePtr handle_;
    SessionPtr session_;
    PointD oldLocation_;
    PointD newLocation_;
};

}  // namespace fr::actions
