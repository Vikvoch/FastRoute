#include "core/actions/TransformMapAction.h"

#include "core/Document.h"
#include "core/Handle.h"
#include "core/LinearAlgebraUtil.h"
#include "core/Session.h"
#include "core/SessionCollection.h"

namespace fr::actions {

TransformMapAction::TransformMapAction(const DocumentPtr& document, const MapPtr& map, const GeneralMatrix& transformation)
    : document_(document), oldMap_(document->map()), newMap_(map), transformation_(transformation) {}

void TransformMapAction::execute() {
    before_.clear();
    for (const auto& session : *document_->sessions()) {
        SessionState state{session, session->initialTransformationMatrix(), {}};
        session->setInitialTransformationMatrix(transformation_ * state.initialMatrix);
        for (const auto& handle : session->handleCollection()) {
            state.handles.push_back({handle, handle->location(), handle->transformationMatrix()});
            handle->setLocation(LinearAlgebraUtil::transform(handle->location(), transformation_));
            handle->setTransformationMatrix(transformation_ * handle->transformationMatrix());
        }
        session->createAdjustedRoute();
        before_.push_back(std::move(state));
    }
    document_->setMap(newMap_);
}

void TransformMapAction::undo() {
    for (const SessionState& state : before_) {
        state.session->setInitialTransformationMatrix(state.initialMatrix);
        for (const HandleState& h : state.handles) {
            h.handle->setLocation(h.location);
            h.handle->setTransformationMatrix(h.matrix);
        }
        state.session->createAdjustedRoute();
    }
    document_->setMap(oldMap_);
}

}  // namespace fr::actions
