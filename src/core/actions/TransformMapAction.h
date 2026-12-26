// FastRoute: replaces the map image with a rotated, cropped or scaled one. The routes move along with it.
#pragma once

#include "core/Foundation.h"
#include "core/Fwd.h"
#include "core/GeneralMatrix.h"
#include "core/actions/IAction.h"

#include <vector>

namespace fr::actions {

class TransformMapAction : public IAction {
public:
    // `transformation` (3 x 3) takes locations in the current map image to `map`.
    TransformMapAction(const DocumentPtr& document, const MapPtr& map, const GeneralMatrix& transformation);

    void execute() override;
    void undo() override;

private:
    struct HandleState {
        HandlePtr handle;
        PointD location;
        GeneralMatrix matrix;
    };
    struct SessionState {
        SessionPtr session;
        GeneralMatrix initialMatrix;
        std::vector<HandleState> handles;
    };

    DocumentPtr document_;
    MapPtr oldMap_;
    MapPtr newMap_;
    GeneralMatrix transformation_;
    std::vector<SessionState> before_;  // so that undo is exact
};

}  // namespace fr::actions
