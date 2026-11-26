// Port of QuickRoute.BusinessEntities.Handle (route adjustment handle).
#pragma once

#include "core/Foundation.h"
#include "core/Fwd.h"
#include "core/GeneralMatrix.h"

#include <optional>

namespace fr {

class Handle {
public:
    enum class HandleType : int { StartHandle = -1, Handle = 0, EndHandle = 1 };

    Handle() = default;
    Handle(const ParameterizedLocation& parameterizedLocation, const PointD& location, const GeneralMatrix& transformationMatrix,
           const IMarkerDrawerPtr& markerDrawer);
    // QuickRoute quirk: the 'type' argument of this overload is ignored (HandleType::Handle is used).
    Handle(const ParameterizedLocation& parameterizedLocation, const PointD& location, const GeneralMatrix& transformationMatrix,
           const IMarkerDrawerPtr& markerDrawer, HandleType type);
    Handle(const ParameterizedLocation& parameterizedLocation, const std::optional<DateTime>& time, const PointD& location,
           const GeneralMatrix& transformationMatrix, const IMarkerDrawerPtr& markerDrawer);
    Handle(const ParameterizedLocation& parameterizedLocation, const std::optional<DateTime>& time, const PointD& location,
           const GeneralMatrix& transformationMatrix, const IMarkerDrawerPtr& markerDrawer, HandleType type);

    const GeneralMatrix& transformationMatrix() const { return transformationMatrix_; }
    GeneralMatrix& transformationMatrix() { return transformationMatrix_; }
    void setTransformationMatrix(const GeneralMatrix& v) { transformationMatrix_ = v; }
    const ParameterizedLocation& parameterizedLocation() const { return parameterizedLocation_; }
    ParameterizedLocation& parameterizedLocation() { return parameterizedLocation_; }
    void setParameterizedLocation(const ParameterizedLocation& v) { parameterizedLocation_ = v; }
    const PointD& location() const { return location_; }
    void setLocation(const PointD& v) { location_ = v; }
    const IMarkerDrawerPtr& markerDrawer() const { return markerDrawer_; }
    void setMarkerDrawer(const IMarkerDrawerPtr& v) { markerDrawer_ = v; }
    HandleType type() const { return type_; }
    void setType(HandleType v) { type_ = v; }
    // Non-serialized.
    const std::optional<DateTime>& time() const { return time_; }
    void setTime(const std::optional<DateTime>& v) { time_ = v; }

    int compareTo(const Handle& other) const { return parameterizedLocation_.compareTo(other.parameterizedLocation_); }

private:
    GeneralMatrix transformationMatrix_;
    ParameterizedLocation parameterizedLocation_;
    PointD location_;
    IMarkerDrawerPtr markerDrawer_;
    HandleType type_ = HandleType::Handle;
    std::optional<DateTime> time_;
};

}  // namespace fr
