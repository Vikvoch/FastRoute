#include "core/Gradient.h"

#include "core/Foundation.h"
#include "core/GraphicsUtil.h"
#include "core/SettingsJson.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QPainter>

#include <algorithm>

namespace fr {

Gradient::Gradient() : Gradient(QColor(255, 255, 255), QColor(0, 0, 0)) {}

Gradient::Gradient(const ColorStops& colorEntries) {
    for (const auto& [color, location] : colorEntries) colorEntries_.push_back(std::make_shared<GradientColorEntry>(color, location));
    createSortedColorEntries();
}

Gradient::Gradient(const QColor& startColor, const QColor& endColor, const ColorStops& additionalColorEntries) {
    colorEntries_.push_back(std::make_shared<GradientColorEntry>(startColor, 0.0));
    colorEntries_.push_back(std::make_shared<GradientColorEntry>(endColor, 1.0));
    for (const auto& [color, location] : additionalColorEntries)
        colorEntries_.push_back(std::make_shared<GradientColorEntry>(color, location));
    createSortedColorEntries();
}

void Gradient::addColor(const QColor& color, double location) {
    if (location < 0.0 || location > 1.0) throw Exception("Location out of range, must be between 0 and 1");
    colorEntries_.push_back(std::make_shared<GradientColorEntry>(color, location));
    createSortedColorEntries();
}

void Gradient::draw(QPainter& g, const QRect& rect, double startLocation, double endLocation, Direction direction,
                    double alphaAdjustment) const {
    // System.Drawing.Rectangle semantics: Right = Left + Width, Bottom = Top + Height.
    const int left = rect.x();
    const int top = rect.y();
    const int right = rect.x() + rect.width();
    const int bottom = rect.y() + rect.height();
    switch (direction) {
        case Direction::Horizontal:
            for (int x = left; x <= right; x++) {
                const double location = startLocation + static_cast<double>(x - left) / static_cast<double>(right - left) *
                                                            (endLocation - startLocation);
                g.fillRect(x, top, 1, rect.height(), GraphicsUtil::alphaAdjustColor(getColor(location), alphaAdjustment));
            }
            break;
        case Direction::Vertical:
            for (int y = top; y <= bottom; y++) {
                const double location = startLocation + static_cast<double>(y - top) / static_cast<double>(bottom - top) *
                                                            (endLocation - startLocation);
                g.fillRect(left, y, rect.width(), 1, GraphicsUtil::alphaAdjustColor(getColor(location), alphaAdjustment));
            }
            break;
        case Direction::ReverseHorizontal:
            for (int x = left; x <= right; x++) {
                const double location = endLocation - static_cast<double>(x - left) / static_cast<double>(right - left) *
                                                          (endLocation - startLocation);
                g.fillRect(x, top, 1, rect.height(), GraphicsUtil::alphaAdjustColor(getColor(location), alphaAdjustment));
            }
            break;
        case Direction::ReverseVertical:
            for (int y = top; y <= bottom; y++) {
                const double location = endLocation - static_cast<double>(y - top) / static_cast<double>(bottom - top) *
                                                          (endLocation - startLocation);
                g.fillRect(left, y, rect.width(), 1, GraphicsUtil::alphaAdjustColor(getColor(location), alphaAdjustment));
            }
            break;
    }
}

QColor Gradient::getColor(double location) const {
    const std::vector<GradientColorEntryPtr> list = createSortedColorEntries();
    if (!list.empty()) {
        if (location <= list.front()->location()) return list.front()->color();
        if (location >= list.back()->location()) return list.back()->color();
        for (size_t i = 1; i < list.size(); i++) {
            if (location <= list[i]->location()) {
                const double t = list[i]->location() == list[i - 1]->location()
                                     ? 0.0
                                     : (location - list[i - 1]->location()) / (list[i]->location() - list[i - 1]->location());
                const QColor& c1 = list[i - 1]->color();
                const QColor& c2 = list[i]->color();
                return colorFromArgb(c1.alpha() + static_cast<int>(t * static_cast<double>(c2.alpha() - c1.alpha())),
                                     c1.red() + static_cast<int>(t * static_cast<double>(c2.red() - c1.red())),
                                     c1.green() + static_cast<int>(t * static_cast<double>(c2.green() - c1.green())),
                                     c1.blue() + static_cast<int>(t * static_cast<double>(c2.blue() - c1.blue())));
            }
        }
    }
    return QColor(0, 0, 0);
}

std::vector<GradientColorEntryPtr> Gradient::createSortedColorEntries() const {
    std::vector<GradientColorEntryPtr> list = colorEntries_;
    // List<T>.Sort is an insertion sort for small lists (stable), so stable_sort reproduces it.
    std::stable_sort(list.begin(), list.end(),
                     [](const GradientColorEntryPtr& a, const GradientColorEntryPtr& b) { return a->compareTo(*b) < 0; });
    return list;
}

bool Gradient::equals(const Gradient& other) const {
    if (name_ != other.name_) return false;
    for (size_t i = 0; i < colorEntries_.size(); i++) {
        // FastRoute: bounds check (the original threw ArgumentOutOfRangeException for a shorter list).
        if (i >= other.colorEntries_.size()) return false;
        if (colorToArgb(colorEntries_[i]->color()) != colorToArgb(other.colorEntries_[i]->color()) ||
            colorEntries_[i]->location() != other.colorEntries_[i]->location())
            return false;
    }
    return true;
}

void Gradient::fillCheckerboardRectangle(QPainter& g, const QRect& rect, int checkerboardBoxSize) {
    const int left = rect.x();
    const int right = rect.x() + rect.width();
    const int bottom = rect.y() + rect.height();
    const QColor brushes[2] = {QColor(211, 211, 211) /* LightGray */, QColor(255, 255, 255)};
    int x = left;
    int brushIndex = 0;
    int row = 0;
    for (int y = rect.y(); y <= bottom; y += checkerboardBoxSize) {
        while (x <= right) {
            g.fillRect(x, y, std::min(checkerboardBoxSize, right - x), std::min(checkerboardBoxSize, bottom - y), brushes[brushIndex]);
            x += checkerboardBoxSize;
            brushIndex = (brushIndex + 1) % 2;
        }
        x = left;
        row++;
        brushIndex = row % 2;
    }
}

void Gradient::save(const QString& saveAsFileName) const {
    QFile file(saveAsFileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) return;
    file.write(QJsonDocument(toJson()).toJson());
}

GradientPtr Gradient::load(const QString& fileName) {
    QFile file(fileName);
    if (!file.open(QIODevice::ReadOnly)) return nullptr;
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) return nullptr;
    GradientPtr gradient = fromJson(doc.object());
    if (gradient) gradient->setFileName(fileName);
    return gradient;
}

GradientPtr Gradient::copy() const {
    auto g = std::make_shared<Gradient>(*this);
    for (auto& e : g->colorEntries_) e = e->copy();
    return g;
}

QJsonObject Gradient::toJson() const {
    QJsonObject o;
    o["name"] = name_;
    QJsonArray colors, locations;
    for (const auto& e : colorEntries_) {
        colors.append(json::fromColor(e->color()));
        locations.append(e->location());
    }
    o["colors"] = colors;
    o["locations"] = locations;
    return o;
}

GradientPtr Gradient::fromJson(const QJsonObject& o) {
    const QJsonArray colors = o.value("colors").toArray();
    const QJsonArray locations = o.value("locations").toArray();
    if (colors.isEmpty() || colors.size() != locations.size()) return nullptr;
    auto g = std::make_shared<Gradient>(ColorStops{});
    for (qsizetype i = 0; i < colors.size(); i++)
        g->colorEntries_.push_back(
            std::make_shared<GradientColorEntry>(json::toColor(colors[i], QColor(0, 0, 0)), locations[i].toDouble()));
    g->name_ = o.value("name").toString();
    return g;
}

}  // namespace fr
