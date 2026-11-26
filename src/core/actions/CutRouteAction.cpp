#include "core/actions/CutRouteAction.h"

#include "core/Session.h"

namespace fr::actions {

CutRouteAction::CutRouteAction(const SessionPtr& session, const ParameterizedLocation& parameterizedLocation, CutType cutType)
    : CutRouteAction(session, parameterizedLocation, std::nullopt, cutType) {}

CutRouteAction::CutRouteAction(const SessionPtr& session, const DateTime& time, CutType cutType)
    : CutRouteAction(session, session->route()->getParameterizedLocationFromTime(time).value(), std::optional<DateTime>(time), cutType) {}

CutRouteAction::CutRouteAction(const SessionPtr& session, const ParameterizedLocation& parameterizedLocation, const std::optional<DateTime>& time,
                               CutType cutType)
    : session_(session), parameterizedLocation_(parameterizedLocation), cutType_(cutType), time_(time) {}

void CutRouteAction::execute() {
    const DateTime time = time_ ? *time_ : session_->route()->getTimeFromParameterizedLocation(parameterizedLocation_);
    cutRouteData_ = session_->route()->cut(parameterizedLocation_, cutType_);
    cutHandlesData_ = session_->cutHandles(parameterizedLocation_, cutType_);
    cutLapsData_ = session_->laps()->cut(time, cutType_);
    session_->setLapTimesToRoute();
    session_->createAdjustedRoute();
}

void CutRouteAction::undo() {
    session_->route()->unCut(*cutRouteData_);
    session_->unCutHandles(*cutHandlesData_);
    session_->laps()->unCut(*cutLapsData_);
    session_->setLapTimesToRoute();
    session_->createAdjustedRoute();
}

}  // namespace fr::actions
