#include "core/HandleCollection.h"

#include <algorithm>

namespace fr {

void HandleCollection::add(const HandlePtr& item) {
    auto it = std::upper_bound(handles_.begin(), handles_.end(), item,
                               [](const HandlePtr& a, const HandlePtr& b) { return a->compareTo(*b) < 0; });
    handles_.insert(it, item);
}

bool HandleCollection::contains(const HandlePtr& item) const {
    return std::any_of(handles_.begin(), handles_.end(), [&](const HandlePtr& h) { return h->compareTo(*item) == 0; });
}

bool HandleCollection::remove(const HandlePtr& item) {
    // OrderedBag.Remove removes an item that compares equal. FastRoute: prefer the identical object if present.
    auto it = std::find(handles_.begin(), handles_.end(), item);
    if (it == handles_.end())
        it = std::find_if(handles_.begin(), handles_.end(), [&](const HandlePtr& h) { return h->compareTo(*item) == 0; });
    if (it == handles_.end()) return false;
    handles_.erase(it);
    return true;
}

int HandleCollection::indexOf(const HandlePtr& handle) const {
    for (int i = 0; i < count(); i++)
        if (handles_[static_cast<size_t>(i)] == handle) return i;
    return -1;
}

HandleCollection::CutHandlesDataPtr HandleCollection::cut(const ParameterizedLocation& parameterizedLocation, CutType cutType) {
    auto data = std::make_shared<CutHandlesData>();
    data->cutParamaterizedLocation = parameterizedLocation;
    data->cutType = cutType;
    switch (cutType) {
        case CutType::Before:
            for (const auto& handle : handles_)
                if (handle->parameterizedLocation() < parameterizedLocation) data->cutHandles.push_back(handle);
            for (const auto& handle : data->cutHandles) remove(handle);
            for (const auto& handle : handles_) handle->setParameterizedLocation(handle->parameterizedLocation() - parameterizedLocation);
            break;
        case CutType::After:
            for (const auto& handle : handles_)
                if (handle->parameterizedLocation() > parameterizedLocation) data->cutHandles.push_back(handle);
            for (const auto& handle : data->cutHandles) remove(handle);
            break;
    }
    return data;
}

void HandleCollection::unCut(const CutHandlesData& cutHandlesData) {
    switch (cutHandlesData.cutType) {
        case CutType::Before:
            for (const auto& handle : handles_) {
                ParameterizedLocation& pl = handle->parameterizedLocation();
                if (pl.segmentIndex() == 0) pl.setValue(pl.value() + cutHandlesData.cutParamaterizedLocation.value());
                pl.setSegmentIndex(pl.segmentIndex() + cutHandlesData.cutParamaterizedLocation.segmentIndex());
            }
            for (const auto& handle : cutHandlesData.cutHandles) add(handle);
            break;
        case CutType::After:
            for (const auto& handle : cutHandlesData.cutHandles) add(handle);
            break;
    }
}

}  // namespace fr
