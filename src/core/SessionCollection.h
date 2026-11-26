// Port of QuickRoute.BusinessEntities.SessionCollection.
#pragma once

#include "core/Fwd.h"

#include <vector>

namespace fr {

class SessionCollection {
public:
    using iterator = std::vector<SessionPtr>::iterator;
    using const_iterator = std::vector<SessionPtr>::const_iterator;

    SessionPtr& operator[](int index) { return sessions_[static_cast<size_t>(index)]; }
    const SessionPtr& operator[](int index) const { return sessions_[static_cast<size_t>(index)]; }
    const SessionPtr& at(int index) const { return sessions_.at(static_cast<size_t>(index)); }
    int count() const { return static_cast<int>(sessions_.size()); }
    int size() const { return count(); }
    bool empty() const { return sessions_.empty(); }
    bool isReadOnly() const { return false; }
    iterator begin() { return sessions_.begin(); }
    iterator end() { return sessions_.end(); }
    const_iterator begin() const { return sessions_.begin(); }
    const_iterator end() const { return sessions_.end(); }

    // Least squares fit of a similarity transformation to all sessions' handles; nullptr if empty.
    TransformationPtr calculateAverageTransformation() const;
    // FastRoute: the same calculation for plain session pointers (used by Session::calculateAverageTransformation).
    static TransformationPtr calculateAverageTransformation(const std::vector<const Session*>& sessions);

    // Shallow copy (same Session objects).
    SessionCollectionPtr copy() const;

    void add(const SessionPtr& item) { sessions_.push_back(item); }
    void clear() { sessions_.clear(); }
    bool contains(const SessionPtr& item) const;
    bool remove(const SessionPtr& item);

private:
    std::vector<SessionPtr> sessions_;
};

}  // namespace fr
