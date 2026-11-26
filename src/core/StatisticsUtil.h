// Port of QuickRoute.BusinessEntities.StatisticsUtil.
#pragma once

#include <vector>

namespace fr {

class StatisticsUtil {
public:
    StatisticsUtil() = delete;

    // Small value-like helper (C# class used only inside lists).
    class WeightedItem {
    public:
        WeightedItem(double weight, double value) : weight_(weight), value_(value) {}
        double weight() const { return weight_; }
        void setWeight(double v) { weight_ = v; }
        double value() const { return value_; }
        void setValue(double v) { value_ = v; }
        double weightedValue() const { return weight_ * value_; }

    private:
        double weight_;
        double value_;
    };

    static double getStandardDeviation(const std::vector<double>& values);
    static double getStandardDeviation(const std::vector<WeightedItem>& items);
};

}  // namespace fr
