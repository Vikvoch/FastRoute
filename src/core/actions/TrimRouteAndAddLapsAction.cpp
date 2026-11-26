#include "core/actions/TrimRouteAndAddLapsAction.h"

#include "core/Lap.h"
#include "core/Route.h"
#include "core/Session.h"

namespace fr::actions {

TrimRouteAndAddLapsAction::TrimRouteAndAddLapsAction(const std::optional<DateTime>& startTime, const std::optional<DateTime>& endTime,
                                                     const std::vector<LapPtr>& laps, const SessionPtr& session)
    : startTime_(startTime), endTime_(endTime), laps_(laps), session_(session) {
    // If the given interval does not overlap the route at all, shift everything to the start of the route.
    if (startTime_ && endTime_ &&
        (*endTime_ < session_->route()->firstWaypoint()->time() || *startTime_ > session_->route()->lastWaypoint()->time()))
        offset_ = session_->route()->firstWaypoint()->time() - *startTime_;
}

void TrimRouteAndAddLapsAction::execute() {
    if (startTime_) {
        startTimeCutAction_ = std::make_shared<CutRouteAction>(session_, *startTime_ + offset_, CutType::Before);
        startTimeCutAction_->execute();
    }
    if (endTime_) {
        endTimeCutAction_ = std::make_shared<CutRouteAction>(session_, *endTime_ + offset_, CutType::After);
        endTimeCutAction_->execute();
    }
    addLapActions_.clear();
    for (const auto& lap : laps_) {
        lap->setTime(lap->time() + offset_);
        if (lap->time() >= session_->route()->firstWaypoint()->time() && lap->time() <= session_->route()->lastWaypoint()->time()) {
            auto addLapAction = std::make_shared<AddLapAction>(lap, session_);
            addLapActions_.push_back(addLapAction);
            addLapAction->execute();
        }
    }
}

void TrimRouteAndAddLapsAction::undo() {
    for (const auto& addLapAction : addLapActions_) addLapAction->undo();
    if (endTimeCutAction_) endTimeCutAction_->undo();
    if (startTimeCutAction_) startTimeCutAction_->undo();
}

}  // namespace fr::actions
