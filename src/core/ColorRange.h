// Port of QuickRoute.BusinessEntities.ColorRange.
#pragma once

#include "core/Event.h"
#include "core/Fwd.h"

#include <QColor>
#include <QJsonObject>

namespace fr {

class ColorRange {
public:
    ColorRange(const GradientPtr& gradient, double startValue, double endValue);

    const GradientPtr& gradient() const { return gradient_; }
    void setGradient(const GradientPtr& v) { gradient_ = v; }

    double startValue() const { return startValue_; }
    void setStartValue(double v);  // raises startValueChanged
    double endValue() const { return endValue_; }
    void setEndValue(double v);    // raises endValueChanged

    QColor getColor(double value) const;
    QColor getColor(double value, int noOfDiscreteSteps) const;

    // C# events (EventHandler): argument is the sender.
    Event<ColorRange*> startValueChanged;
    Event<ColorRange*> endValueChanged;

    // FastRoute: deep copy (gradient copied too; event handlers are not copied, like the
    // original BinaryFormatter round-trip) and JSON persistence.
    ColorRangePtr copy() const;
    QJsonObject toJson() const;
    static ColorRangePtr fromJson(const QJsonObject& o);  // nullptr if the gradient is missing/invalid

private:
    double getLocationFromValue(double value) const;

    GradientPtr gradient_;
    double startValue_ = 0.0;
    double endValue_ = 0.0;
};

}  // namespace fr
