// Port of QuickRoute.BusinessEntities.Actions.AddTimeOffsetToSessionAction.
#pragma once

#include "core/Foundation.h"
#include "core/Fwd.h"
#include "core/actions/IAction.h"

namespace fr::actions {

class AddTimeOffsetToSessionAction : public IAction {
public:
    AddTimeOffsetToSessionAction(const SessionPtr& session, const TimeSpan& timeOffset) : session_(session), timeOffset_(timeOffset) {}

    const TimeSpan& timeOffset() const { return timeOffset_; }
    void setTimeOffset(const TimeSpan& v) { timeOffset_ = v; }
    const SessionPtr& session() const { return session_; }
    void setSession(const SessionPtr& v) { session_ = v; }

    void execute() override;
    void undo() override;

private:
    SessionPtr session_;
    TimeSpan timeOffset_;
};

}  // namespace fr::actions
