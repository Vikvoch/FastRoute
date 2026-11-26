// Port of QuickRoute.BusinessEntities.Exporters.KmlMarkerStyle.
#pragma once

#include "core/exporters/KmlLineStyle.h"

namespace fr::exporters {

class KmlMarkerStyle;
using KmlMarkerStylePtr = std::shared_ptr<KmlMarkerStyle>;

class KmlMarkerStyle {
public:
    KmlMarkerStyle() = default;
    const QColor& color() const { return color_; }
    void setColor(const QColor& v) { color_ = v; }
    double size() const { return size_; }
    void setSize(double v) { size_ = v; }
    QString getColorAsString() const { return kmlColorString(color_); }
    bool equals(const KmlMarkerStyle& o) const { return color_.rgba() == o.color_.rgba() && size_ == o.size_; }
    bool operator==(const KmlMarkerStyle& o) const { return equals(o); }
    KmlMarkerStylePtr clone() const { return std::make_shared<KmlMarkerStyle>(*this); }

    QJsonObject toJson() const;
    static KmlMarkerStylePtr fromJson(const QJsonObject& o);

private:
    QColor color_ = colorFromArgb(160, 255, 0, 0);  // Color.FromArgb(160, Color.Red)
    double size_ = 8.0;
};

}  // namespace fr::exporters
