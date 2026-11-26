// Port of QuickRoute.BusinessEntities.Actions.EditLapAction.
#pragma once

#include "core/Foundation.h"
#include "core/Fwd.h"
#include "core/actions/IAction.h"

namespace fr::actions {

class EditLapAction : public IAction {
public:
    // 'lap' already holds the new values; 'oldLap' holds the values to restore on undo.
    EditLapAction(const LapPtr& lap, const LapPtr& oldLap, const SessionPtr& session);

    const LapPtr& lap() const { return lap_; }
    void setLap(const LapPtr& v) { lap_ = v; }
    const SessionPtr& session() const { return session_; }
    void setSession(const SessionPtr& v) { session_ = v; }

    void execute() override;
    void undo() override;

private:
    LapPtr lap_;
    SessionPtr session_;
    LapPtr oldLap_;
    LapPtr newLap_;
};

}  // namespace fr::actions
