// Port of QuickRoute.BusinessEntities.Gradient.
#pragma once

#include "core/Fwd.h"
#include "core/GradientColorEntry.h"

#include <QColor>
#include <QJsonObject>
#include <QRect>
#include <QString>

#include <utility>
#include <vector>

class QPainter;

namespace fr {

class Gradient {
public:
    enum class Direction : int { Horizontal = 0, Vertical, ReverseHorizontal, ReverseVertical };

    using ColorStops = std::vector<std::pair<QColor, double>>;  // (color, location) pairs

    // White -> Black
    Gradient();
    // C# Gradient(params object[] colorEntryParamArray): color/location pairs.
    explicit Gradient(const ColorStops& colorEntries);
    // C# Gradient(Color startColor, Color endColor, params object[] colorEntryParamArray)
    Gradient(const QColor& startColor, const QColor& endColor, const ColorStops& additionalColorEntries = {});

    // Unsorted, in insertion order (like the original list).
    const std::vector<GradientColorEntryPtr>& colorEntries() const { return colorEntries_; }
    std::vector<GradientColorEntryPtr>& colorEntries() { return colorEntries_; }
    void setColorEntries(const std::vector<GradientColorEntryPtr>& v) { colorEntries_ = v; }

    const QString& name() const { return name_; }
    void setName(const QString& v) { name_ = v; }
    const QString& fileName() const { return fileName_; }
    void setFileName(const QString& v) { fileName_ = v; }

    // Throws fr::Exception if location is outside [0, 1].
    void addColor(const QColor& color, double location);

    // Per-pixel line drawing exactly like the original (rect uses .NET semantics: right = x + width,
    // bottom = y + height, and the loop includes the right/bottom coordinate).
    void draw(QPainter& g, const QRect& rect, double startLocation, double endLocation, Direction direction,
              double alphaAdjustment = 0.0) const;

    QColor getColor(double location) const;

    // C# Equals(object): compares name and the (unsorted) color entries.
    bool equals(const Gradient& other) const;
    bool operator==(const Gradient& other) const { return equals(other); }

    static void fillCheckerboardRectangle(QPainter& g, const QRect& rect, int checkerboardBoxSize);

    // FastRoute: gradients are stored as JSON files (the original used BinaryFormatter).
    void save(const QString& saveAsFileName) const;
    static GradientPtr load(const QString& fileName);  // nullptr on failure; sets fileName

    // FastRoute: deep copy and JSON persistence.
    GradientPtr copy() const;
    QJsonObject toJson() const;
    static GradientPtr fromJson(const QJsonObject& o);  // nullptr if no valid color entries

private:
    std::vector<GradientColorEntryPtr> createSortedColorEntries() const;

    QString name_;
    QString fileName_;
    std::vector<GradientColorEntryPtr> colorEntries_;
};

}  // namespace fr
