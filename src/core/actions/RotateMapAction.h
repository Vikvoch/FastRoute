// Port of QuickRoute.BusinessEntities.Actions.RotateMapAction (a no-op in the original).
#pragma once

#include "core/Foundation.h"
#include "core/Fwd.h"
#include "core/actions/IAction.h"

namespace fr::actions {

class RotateMapAction : public IAction {
public:
    RotateMapAction(double angle, const DocumentPtr& document) : angle_(angle), document_(document) {}

    double angle() const { return angle_; }
    void setAngle(double v) { angle_ = v; }
    const DocumentPtr& document() const { return document_; }
    void setDocument(const DocumentPtr& v) { document_ = v; }

    void execute() override {}
    void undo() override {}

private:
    double angle_;
    DocumentPtr document_;
};

}  // namespace fr::actions
