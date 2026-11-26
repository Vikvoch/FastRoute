// Port of QuickRoute.BusinessEntities.Actions.DeleteLapAction.
#pragma once

#include "core/Foundation.h"
#include "core/Fwd.h"
#include "core/actions/IAction.h"

namespace fr::actions {

class DeleteLapAction : public IAction {
public:
    DeleteLapAction(const LapPtr& lap, const SessionPtr& session) : lap_(lap), session_(session) {}

    const LapPtr& lap() const { return lap_; }
    void setLap(const LapPtr& v) { lap_ = v; }
    const SessionPtr& session() const { return session_; }
    void setSession(const SessionPtr& v) { session_ = v; }

    void execute() override;
    void undo() override;

private:
    LapPtr lap_;
    SessionPtr session_;
};

}  // namespace fr::actions
