#include "core/LapCollection.h"

#include <algorithm>

namespace fr {

void LapCollection::insertSorted(const LapPtr& item) {
    // OrderedBag.Add places a new item after all equal items.
    auto it = std::upper_bound(laps_.begin(), laps_.end(), item, [](const LapPtr& a, const LapPtr& b) { return a->compareTo(*b) < 0; });
    laps_.insert(it, item);
}

void LapCollection::add(const LapPtr& item) {
    item->setTime(item->time().toUniversalTime());
    insertSorted(item);
}

void LapCollection::addRange(const std::vector<LapPtr>& items) {
    for (const auto& item : items) {
        item->setTime(item->time().toUniversalTime());
        insertSorted(item);
    }
}

bool LapCollection::contains(const LapPtr& item) const {
    return std::any_of(laps_.begin(), laps_.end(), [&](const LapPtr& l) { return l->compareTo(*item) == 0; });
}

bool LapCollection::remove(const LapPtr& item) {
    // OrderedBag.Remove removes an item that compares equal. FastRoute: prefer the identical object if present.
    auto it = std::find(laps_.begin(), laps_.end(), item);
    if (it == laps_.end()) it = std::find_if(laps_.begin(), laps_.end(), [&](const LapPtr& l) { return l->compareTo(*item) == 0; });
    if (it == laps_.end()) return false;
    laps_.erase(it);
    return true;
}

void LapCollection::ensureUtcTimes() {
    std::vector<LapPtr> list;
    for (const auto& lap : laps_) {
        lap->setTime(lap->time().toUniversalTime());
        list.push_back(lap);
    }
    clear();
    for (const auto& lap : list) insertSorted(lap);  // OrderedBag.AddMany
}

LapCollection::CutLapsDataPtr LapCollection::cut(const DateTime& time, CutType cutType) {
    auto cutLapsData = std::make_shared<CutLapsData>();
    switch (cutType) {
        case CutType::Before: {
            for (const auto& lap : laps_)
                if (lap->time() <= time) cutLapsData->cutLaps.push_back(lap);
            for (const auto& lap : cutLapsData->cutLaps) remove(lap);
            if (!cutLapsData->cutLaps.empty()) {
                auto startLap = std::make_shared<Lap>(time, LapType::Start);
                add(startLap);
                cutLapsData->addedLaps.push_back(startLap);
            }
            break;
        }
        case CutType::After: {
            for (const auto& lap : laps_)
                if (lap->time() >= time) cutLapsData->cutLaps.push_back(lap);
            for (const auto& lap : cutLapsData->cutLaps) remove(lap);
            if (!cutLapsData->cutLaps.empty()) {
                auto stopLap = std::make_shared<Lap>(time, LapType::Stop);
                add(stopLap);
                cutLapsData->addedLaps.push_back(stopLap);
            }
            break;
        }
    }
    return cutLapsData;
}

void LapCollection::unCut(const CutLapsData& cutLapsData) {
    for (const auto& lap : cutLapsData.cutLaps) add(lap);
    for (const auto& lap : cutLapsData.addedLaps) remove(lap);
}

void LapCollection::addTimeOffset(const TimeSpan& offset) {
    for (const auto& lap : laps_) lap->setTime(lap->time().add(offset));
}

bool LapCollection::exists(const DateTime& time, int numberOfTimes) const {
    int count = 0;
    for (const auto& lap : laps_)
        if (lap->time() == time) count++;
    return count >= numberOfTimes;
}

}  // namespace fr
