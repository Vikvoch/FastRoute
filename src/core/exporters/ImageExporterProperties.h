// Port of QuickRoute.BusinessEntities.Exporters.ImageExporterProperties.
#pragma once

#include "core/Document.h"
#include "core/Fwd.h"
#include "core/JpegEncodingInfo.h"
#include "core/exporters/ColorRangeProperties.h"

#include <optional>

namespace fr::exporters {

class ImageExporterProperties {
public:
    const SessionSettingsPtr& sessionSettings() const { return sessionSettings_; }
    void setSessionSettings(const SessionSettingsPtr& v) { sessionSettings_ = v; }
    const IImageEncodingInfoPtr& encodingInfo() const { return encodingInfo_; }
    void setEncodingInfo(const IImageEncodingInfoPtr& v) { encodingInfo_ = v; }
    double percentualSize() const { return percentualSize_; }
    void setPercentualSize(double v) { percentualSize_ = v; }
    Document::RouteDrawingMode routeDrawingMode() const { return routeDrawingMode_; }
    void setRouteDrawingMode(Document::RouteDrawingMode v) { routeDrawingMode_ = v; }
    bool showMap() const { return showMap_; }
    void setShowMap(bool v) { showMap_ = v; }
    WaypointAttribute colorCodingAttribute() const { return colorCodingAttribute_; }
    void setColorCodingAttribute(WaypointAttribute v) { colorCodingAttribute_ = v; }
    const std::optional<WaypointAttribute>& secondaryColorCodingAttribute() const { return secondaryColorCodingAttribute_; }
    void setSecondaryColorCodingAttribute(const std::optional<WaypointAttribute>& v) { secondaryColorCodingAttribute_ = v; }
    const ColorRangePropertiesPtr& colorRangeProperties() const { return colorRangeProperties_; }
    void setColorRangeProperties(const ColorRangePropertiesPtr& v) { colorRangeProperties_ = v; }

private:
    SessionSettingsPtr sessionSettings_;
    IImageEncodingInfoPtr encodingInfo_ = std::make_shared<JpegEncodingInfo>(0.8);
    double percentualSize_ = 1.0;
    Document::RouteDrawingMode routeDrawingMode_ = Document::RouteDrawingMode::Extended;
    bool showMap_ = true;
    WaypointAttribute colorCodingAttribute_ = WaypointAttribute::Pace;
    std::optional<WaypointAttribute> secondaryColorCodingAttribute_;
    ColorRangePropertiesPtr colorRangeProperties_;
};
using ImageExporterPropertiesPtr = std::shared_ptr<ImageExporterProperties>;

}  // namespace fr::exporters
