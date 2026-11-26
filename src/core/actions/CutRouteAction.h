// Port of QuickRoute.BusinessEntities.Actions.CutRouteAction.
#pragma once

#include "core/Foundation.h"
#include "core/Fwd.h"
#include "core/actions/IAction.h"
#include "core/CutType.h"
#include "core/HandleCollection.h"
#include "core/LapCollection.h"
#include "core/Route.h"

namespace fr::actions {

class CutRouteAction : public IAction {
public:
    CutRouteAction(const SessionPtr& session, const ParameterizedLocation& parameterizedLocation, CutType cutType);
    CutRouteAction(const SessionPtr& session, const DateTime& time, CutType cutType);

    const SessionPtr& session() const { return session_; }
    void setSession(const SessionPtr& v) { session_ = v; }
    const ParameterizedLocation& parameterizedLocation() const { return parameterizedLocation_; }
    void setParameterizedLocation(const ParameterizedLocation& v) { parameterizedLocation_ = v; }
    CutType cutType() const { return cutType_; }
    void setCutType(CutType v) { cutType_ = v; }
    const std::optional<DateTime>& time() const { return time_; }
    void setTime(const std::optional<DateTime>& v) { time_ = v; }

    void execute() override;
    void undo() override;

private:
    CutRouteAction(const SessionPtr& session, const ParameterizedLocation& parameterizedLocation, const std::optional<DateTime>& time,
                   CutType cutType);

    SessionPtr session_;
    ParameterizedLocation parameterizedLocation_;
    CutType cutType_;
    Route::CutRouteDataPtr cutRouteData_;
    LapCollection::CutLapsDataPtr cutLapsData_;
    HandleCollection::CutHandlesDataPtr cutHandlesData_;
    std::optional<DateTime> time_;
};

}  // namespace fr::actions
