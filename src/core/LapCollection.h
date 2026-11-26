// Port of QuickRoute.BusinessEntities.LapCollection (an OrderedBag<Lap>, sorted by Lap::compareTo).
#pragma once

#include "core/CutType.h"
#include "core/Foundation.h"
#include "core/Fwd.h"
#include "core/Lap.h"

#include <vector>

namespace fr {

class LapCollection {
public:
    struct CutLapsData {
        std::vector<LapPtr> cutLaps;
        std::vector<LapPtr> addedLaps;
    };
    using CutLapsDataPtr = std::shared_ptr<CutLapsData>;

    using const_iterator = std::vector<LapPtr>::const_iterator;

    const LapPtr& operator[](int index) const { return laps_[static_cast<size_t>(index)]; }
    const LapPtr& at(int index) const { return laps_.at(static_cast<size_t>(index)); }
    int count() const { return static_cast<int>(laps_.size()); }
    int size() const { return count(); }
    bool empty() const { return laps_.empty(); }
    bool isReadOnly() const { return false; }
    const_iterator begin() const { return laps_.begin(); }
    const_iterator end() const { return laps_.end(); }
    // Snapshot of the sorted laps.
    const std::vector<LapPtr>& toVector() const { return laps_; }

    // Converts the lap time to UTC and inserts it in sorted position (after equal items).
    void add(const LapPtr& item);
    void addRange(const std::vector<LapPtr>& items);
    void clear() { laps_.clear(); }
    // True if a lap comparing equal (same time and type) is in the collection.
    bool contains(const LapPtr& item) const;
    bool remove(const LapPtr& item);

    void ensureUtcTimes();
    CutLapsDataPtr cut(const DateTime& time, CutType cutType);
    void unCut(const CutLapsData& cutLapsData);
    void addTimeOffset(const TimeSpan& offset);
    bool exists(const DateTime& time, int numberOfTimes = 1) const;

private:
    void insertSorted(const LapPtr& item);

    std::vector<LapPtr> laps_;
};

}  // namespace fr
