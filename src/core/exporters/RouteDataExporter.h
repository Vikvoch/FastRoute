// Port of QuickRoute.BusinessEntities.Exporters.RouteDataExporter: writes route property values sampled at equal
// time intervals as XML (<Route><Segment><Sample attr="..."/>...).
#pragma once

#include "core/Fwd.h"
#include "core/exporters/ExportRouteDataSettings.h"

class QIODevice;

namespace fr::exporters {

class RouteDataExporter {
public:
    RouteDataExporter(const SessionPtr& session, QIODevice* outputStream)
        : session_(session), outputStream_(outputStream), settings_(std::make_shared<ExportRouteDataSettings>()) {}
    const SessionPtr& session() const { return session_; }
    QIODevice* outputStream() const { return outputStream_; }
    const ExportRouteDataSettingsPtr& settings() const { return settings_; }
    void setSettings(const ExportRouteDataSettingsPtr& v) { settings_ = v; }

    void exportRouteData();
    void export_() { exportRouteData(); }

private:
    SessionPtr session_;
    QIODevice* outputStream_;
    ExportRouteDataSettingsPtr settings_;
};

}  // namespace fr::exporters
