// Port of QuickRoute.BusinessEntities.RoutePropertyType.
//
// The C# System.Type of the RouteProperty subclass is represented by its C# class name
// (e.g. "AverageRoutePace"). The C# constructor RoutePropertyType(RouteProperty rp) copies rp's type and,
// for momentaneous / span properties, Location resp. Start/End; construct it from those values here
// (the routeproperties module can add a convenience factory).
#pragma once

#include "core/Foundation.h"
#include "core/Fwd.h"

#include <QString>

#include <functional>

namespace fr {

class RoutePropertyType {
public:
    explicit RoutePropertyType(const QString& type, const OptPL& momentaneousLocation = std::nullopt,
                               const OptPL& spanStart = std::nullopt, const OptPL& spanEnd = std::nullopt)
        : type_(type), momentaneousLocation_(momentaneousLocation), spanStart_(spanStart), spanEnd_(spanEnd) {}

    const QString& type() const { return type_; }
    void setType(const QString& v) { type_ = v; }
    const OptPL& momentaneousLocation() const { return momentaneousLocation_; }
    void setMomentaneousLocation(const OptPL& v) { momentaneousLocation_ = v; }
    const OptPL& spanStart() const { return spanStart_; }
    void setSpanStart(const OptPL& v) { spanStart_ = v; }
    const OptPL& spanEnd() const { return spanEnd_; }
    void setSpanEnd(const OptPL& v) { spanEnd_ = v; }

    bool equals(const RoutePropertyType& o) const {
        return type_ == o.type_ && momentaneousLocation_ == o.momentaneousLocation_ && spanStart_ == o.spanStart_ &&
               spanEnd_ == o.spanEnd_;
    }
    bool operator==(const RoutePropertyType& o) const { return equals(o); }

    size_t getHashCode() const {
        auto hpl = [](const OptPL& pl) -> size_t {
            if (!pl) return 0;
            return std::hash<int>()(pl->segmentIndex()) * 31u ^ std::hash<double>()(pl->value());
        };
        size_t h = qHash(type_);
        h = (h * 397) ^ hpl(momentaneousLocation_);
        h = (h * 397) ^ hpl(spanStart_);
        return (h * 397) ^ hpl(spanEnd_);
    }

private:
    QString type_;
    OptPL momentaneousLocation_;
    OptPL spanStart_;
    OptPL spanEnd_;
};

}  // namespace fr

template <>
struct std::hash<fr::RoutePropertyType> {
    size_t operator()(const fr::RoutePropertyType& t) const { return t.getHashCode(); }
};
