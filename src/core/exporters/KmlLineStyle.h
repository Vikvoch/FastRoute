// Port of QuickRoute.BusinessEntities.Exporters.KmlLineStyle.
#pragma once

#include "core/Foundation.h"

#include <QColor>
#include <QJsonObject>
#include <QString>

#include <memory>

namespace fr::exporters {

class KmlLineStyle;
using KmlLineStylePtr = std::shared_ptr<KmlLineStyle>;

// KML color "AABBGGRR" (Color.A/B/G/R formatted as X2)
QString kmlColorString(const QColor& c);

class KmlLineStyle {
public:
    KmlLineStyle() = default;
    const QColor& color() const { return color_; }
    void setColor(const QColor& v) { color_ = v; }
    double width() const { return width_; }
    void setWidth(double v) { width_ = v; }
    QString getColorAsString() const { return kmlColorString(color_); }
    bool equals(const KmlLineStyle& o) const { return color_.rgba() == o.color_.rgba() && width_ == o.width_; }
    bool operator==(const KmlLineStyle& o) const { return equals(o); }
    KmlLineStylePtr clone() const { return std::make_shared<KmlLineStyle>(*this); }

    QJsonObject toJson() const;
    static KmlLineStylePtr fromJson(const QJsonObject& o);

private:
    QColor color_ = colorFromArgb(160, 255, 0, 0);  // Color.FromArgb(160, Color.Red)
    double width_ = 4.0;
};

}  // namespace fr::exporters
