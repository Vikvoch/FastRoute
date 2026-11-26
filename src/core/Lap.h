// Port of QuickRoute.BusinessEntities.Lap.
#pragma once

#include "core/Foundation.h"
#include "core/Fwd.h"
#include "core/LapType.h"

namespace fr {

class Lap {
public:
    Lap() = default;
    Lap(const DateTime& time, LapType lapType) : time_(time), lapType_(lapType) {}
    Lap(const DateTime& time, LapType lapType, const QString& description) : time_(time), lapType_(lapType), description_(description) {}
    virtual ~Lap() = default;

    const DateTime& time() const { return time_; }
    void setTime(const DateTime& v) { time_ = v; }
    LapType lapType() const { return lapType_; }
    void setLapType(LapType v) { lapType_ = v; }
    const QString& description() const { return description_; }  // may be a null QString (C# null)
    void setDescription(const QString& v) { description_ = v; }

    LongLat getLocation(const Route& route) const;

    // Orders by time; for equal times Stop < Lap < Start (negated LapType order), like the original.
    int compareTo(const Lap& other) const;

    // Memberwise clone (C# ICloneable.Clone()).
    virtual LapPtr clone() const { return std::make_shared<Lap>(*this); }

private:
    DateTime time_;
    LapType lapType_ = static_cast<LapType>(0);
    QString description_;
};

}  // namespace fr
