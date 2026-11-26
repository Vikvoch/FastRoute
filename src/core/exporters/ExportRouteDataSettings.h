// Port of QuickRoute.BusinessEntities.Exporters.ExportRouteDataSettings.
// FastRoute: toJson()/fromJson() for ApplicationSettings::exportRouteDataSettingsJson().
#pragma once

#include "core/ApplicationSettings.h"
#include "core/Foundation.h"
#include "core/exporters/RouteDataExportAttributes.h"

#include <QJsonObject>

#include <optional>

namespace fr::exporters {

class ExportRouteDataSettings;
using ExportRouteDataSettingsPtr = std::shared_ptr<ExportRouteDataSettings>;

class ExportRouteDataSettings {
public:
    ExportRouteDataSettings() = default;

    const DateTime& zeroTime() const { return zeroTime_; }
    void setZeroTime(const DateTime& v) { zeroTime_ = v; }
    const TimeSpan& samplingInterval() const { return samplingInterval_; }
    void setSamplingInterval(const TimeSpan& v) { samplingInterval_ = v; }
    // Obsolete in the original (kept for the serialization contract).
    RouteDataExportAttributes includedAttributes() const { return includedAttributes_; }
    void setIncludedAttributes(RouteDataExportAttributes v) { includedAttributes_ = v; }

    // Getter semantics as in the original: null -> all available types; completed with newly available types.
    SelectableRoutePropertyTypeNameCollection& routePropertyTypes();
    void setRoutePropertyTypes(const SelectableRoutePropertyTypeNameCollection& v) { routePropertyTypes_ = v; }

    static SelectableRoutePropertyTypeNameCollection availableRoutePropertyTypes();

    ExportRouteDataSettingsPtr clone() const { return std::make_shared<ExportRouteDataSettings>(*this); }
    QJsonObject toJson() const;
    static ExportRouteDataSettingsPtr fromJson(const QJsonObject& o);

private:
    DateTime zeroTime_ = DateTime(2000, 1, 1, 0, 0, 0, 0, DateTimeKind::Utc);
    TimeSpan samplingInterval_ = TimeSpan(0, 0, 1);
    RouteDataExportAttributes includedAttributes_ = RouteDataExportAttributes::None;
    std::optional<SelectableRoutePropertyTypeNameCollection> routePropertyTypes_;  // nullopt = C# null
};

}  // namespace fr::exporters
