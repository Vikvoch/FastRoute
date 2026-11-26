#include "core/StatisticsUtil.h"

#include <cmath>

namespace fr {

double StatisticsUtil::getStandardDeviation(const std::vector<double>& values) {
    const double count = static_cast<double>(values.size());
    if (count == 0.0) return 0.0;
    double sum = 0.0;
    double sumOfSquares = 0.0;
    for (double value : values) {
        sum += value;
        sumOfSquares += value * value;
    }
    double variance = sumOfSquares / count - sum / count * (sum / count);
    if (variance < 0.0) variance = 0.0;
    return std::sqrt(variance);
}

double StatisticsUtil::getStandardDeviation(const std::vector<WeightedItem>& items) {
    if (items.empty()) return 0.0;
    double weightedSum = 0.0;
    double weightedSumOfSquares = 0.0;
    double totalWeight = 0.0;
    for (const auto& item : items) {
        weightedSum += item.weightedValue();
        weightedSumOfSquares += item.weight() * item.value() * item.value();
        totalWeight += item.weight();
    }
    double variance = weightedSumOfSquares / totalWeight - weightedSum / totalWeight * (weightedSum / totalWeight);
    if (variance < 0.0) variance = 0.0;
    return std::sqrt(variance);
}

}  // namespace fr
