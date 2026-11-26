// Port of QuickRoute.BusinessEntities.HandleCollection (an OrderedBag<Handle>, sorted by parameterized location).
#pragma once

#include "core/CutType.h"
#include "core/Foundation.h"
#include "core/Fwd.h"
#include "core/Handle.h"

#include <vector>

namespace fr {

class HandleCollection {
public:
    struct CutHandlesData {
        std::vector<HandlePtr> cutHandles;
        ParameterizedLocation cutParamaterizedLocation;  // (sic, original spelling)
        CutType cutType = CutType::Before;
    };
    using CutHandlesDataPtr = std::shared_ptr<CutHandlesData>;

    using const_iterator = std::vector<HandlePtr>::const_iterator;

    const HandlePtr& operator[](int index) const { return handles_[static_cast<size_t>(index)]; }
    const HandlePtr& at(int index) const { return handles_.at(static_cast<size_t>(index)); }
    int count() const { return static_cast<int>(handles_.size()); }
    int size() const { return count(); }
    bool empty() const { return handles_.empty(); }
    bool isReadOnly() const { return false; }
    const_iterator begin() const { return handles_.begin(); }
    const_iterator end() const { return handles_.end(); }
    const std::vector<HandlePtr>& toVector() const { return handles_; }

    // Inserts in sorted position (after equal items).
    void add(const HandlePtr& item);
    void clear() { handles_.clear(); }
    // True if a handle at an equal parameterized location is in the collection (OrderedBag semantics).
    bool contains(const HandlePtr& item) const;
    bool remove(const HandlePtr& item);
    // Index of this exact handle object, or -1.
    int indexOf(const HandlePtr& handle) const;

    CutHandlesDataPtr cut(const ParameterizedLocation& parameterizedLocation, CutType cutType);
    void unCut(const CutHandlesData& cutHandlesData);

private:
    std::vector<HandlePtr> handles_;
};

}  // namespace fr
