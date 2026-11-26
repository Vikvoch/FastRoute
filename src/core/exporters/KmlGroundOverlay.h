// Port of QuickRoute.BusinessEntities.Exporters.KmlGroundOverlay.
#pragma once

#include <QString>

#include <memory>

namespace fr::exporters {

class KmlGroundOverlay {
public:
    enum class GroundOverlayType : int { File = 0, Url };
    KmlGroundOverlay(const QString& href, GroundOverlayType type) : href_(href), type_(type) {}
    GroundOverlayType type() const { return type_; }
    const QString& href() const { return href_; }

private:
    QString href_;
    GroundOverlayType type_;
};
using KmlGroundOverlayPtr = std::shared_ptr<KmlGroundOverlay>;

}  // namespace fr::exporters
