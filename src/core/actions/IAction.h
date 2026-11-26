// Port of QuickRoute.BusinessEntities.Actions.IAction (undo/redo command).
#pragma once

#include "core/Fwd.h"

namespace fr::actions {

class IAction {
public:
    virtual ~IAction() = default;
    virtual void execute() = 0;
    virtual void undo() = 0;
};

}  // namespace fr::actions
