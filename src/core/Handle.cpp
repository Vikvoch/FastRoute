#include "core/Handle.h"

namespace fr {

Handle::Handle(const ParameterizedLocation& parameterizedLocation, const PointD& location, const GeneralMatrix& transformationMatrix,
               const IMarkerDrawerPtr& markerDrawer)
    : Handle(parameterizedLocation, location, transformationMatrix, markerDrawer, HandleType::Handle) {}

Handle::Handle(const ParameterizedLocation& parameterizedLocation, const PointD& location, const GeneralMatrix& transformationMatrix,
               const IMarkerDrawerPtr& markerDrawer, HandleType /*type*/)
    : Handle(parameterizedLocation, std::nullopt, location, transformationMatrix, markerDrawer, HandleType::Handle) {}

Handle::Handle(const ParameterizedLocation& parameterizedLocation, const std::optional<DateTime>& time, const PointD& location,
               const GeneralMatrix& transformationMatrix, const IMarkerDrawerPtr& markerDrawer)
    : Handle(parameterizedLocation, time, location, transformationMatrix, markerDrawer, HandleType::Handle) {}

Handle::Handle(const ParameterizedLocation& parameterizedLocation, const std::optional<DateTime>& time, const PointD& location,
               const GeneralMatrix& transformationMatrix, const IMarkerDrawerPtr& markerDrawer, HandleType type)
    : transformationMatrix_(transformationMatrix),
      parameterizedLocation_(parameterizedLocation),
      location_(location),
      markerDrawer_(markerDrawer),
      type_(type),
      time_(time) {}

}  // namespace fr
