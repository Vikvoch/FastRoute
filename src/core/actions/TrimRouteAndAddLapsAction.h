// Port of QuickRoute.BusinessEntities.Actions.TrimRouteAndAddLapsAction.
#pragma once

#include "core/Foundation.h"
#include "core/Fwd.h"
#include "core/actions/IAction.h"
#include "core/actions/AddLapAction.h"
#include "core/actions/CutRouteAction.h"

namespace fr::actions {

class TrimRouteAndAddLapsAction : public IAction {
public:
    TrimRouteAndAddLapsAction() = default;
    TrimRouteAndAddLapsAction(const std::optional<DateTime>& startTime, const std::optional<DateTime>& endTime, const std::vector<LapPtr>& laps,
                              const SessionPtr& session);

    const std::optional<DateTime>& startTime() const { return startTime_; }
    void setStartTime(const std::optional<DateTime>& v) { startTime_ = v; }
    const std::optional<DateTime>& endTime() const { return endTime_; }
    void setEndTime(const std::optional<DateTime>& v) { endTime_ = v; }
    const std::vector<LapPtr>& laps() const { return laps_; }
    void setLaps(const std::vector<LapPtr>& v) { laps_ = v; }
    const SessionPtr& session() const { return session_; }
    void setSession(const SessionPtr& v) { session_ = v; }

    void execute() override;
    void undo() override;

private:
    CutRouteActionPtr startTimeCutAction_;
    CutRouteActionPtr endTimeCutAction_;
    std::vector<AddLapActionPtr> addLapActions_;
    TimeSpan offset_;
    std::optional<DateTime> startTime_;
    std::optional<DateTime> endTime_;
    std::vector<LapPtr> laps_;
    SessionPtr session_;
};

}  // namespace fr::actions
