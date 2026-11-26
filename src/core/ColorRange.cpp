#include "core/ColorRange.h"

#include "core/Gradient.h"
#include "core/SettingsJson.h"

#include <algorithm>
#include <cmath>

namespace fr {

ColorRange::ColorRange(const GradientPtr& gradient, double startValue, double endValue)
    : gradient_(gradient), startValue_(startValue), endValue_(endValue) {}

void ColorRange::setStartValue(double v) {
    startValue_ = v;
    startValueChanged(this);
}

void ColorRange::setEndValue(double v) {
    endValue_ = v;
    endValueChanged(this);
}

QColor ColorRange::getColor(double value) const { return gradient_->getColor(getLocationFromValue(value)); }

QColor ColorRange::getColor(double value, int noOfDiscreteSteps) const {
    const double stepSize = (endValue_ - startValue_) / static_cast<double>(noOfDiscreteSteps);
    int step = static_cast<int>(std::floor((value - startValue_) / stepSize));
    step = std::min(noOfDiscreteSteps - 1, step);
    step = std::max(0, step);
    const double steppedValue = startValue_ + (static_cast<double>(step) + 0.5) * stepSize;
    return gradient_->getColor(getLocationFromValue(steppedValue));
}

double ColorRange::getLocationFromValue(double value) const {
    if (startValue_ == endValue_) return 0.0;
    return (value - startValue_) / (endValue_ - startValue_);
}

ColorRangePtr ColorRange::copy() const {
    return std::make_shared<ColorRange>(gradient_ ? gradient_->copy() : nullptr, startValue_, endValue_);
}

QJsonObject ColorRange::toJson() const {
    QJsonObject o;
    if (gradient_) o["gradient"] = gradient_->toJson();
    o["startValue"] = startValue_;
    o["endValue"] = endValue_;
    return o;
}

ColorRangePtr ColorRange::fromJson(const QJsonObject& o) {
    GradientPtr gradient = Gradient::fromJson(o.value("gradient").toObject());
    if (!gradient) return nullptr;
    return std::make_shared<ColorRange>(gradient, json::toDouble(o, "startValue", 0.0), json::toDouble(o, "endValue", 0.0));
}

}  // namespace fr
