// Port of QuickRoute.BusinessEntities.Exporters.GpxExporter (GPX 1.1 with SportTracks heart rate / splits and
// QuickRoute map reading extensions).
#pragma once

#include "core/Fwd.h"

class QIODevice;

namespace fr::exporters {

class GpxExporter {
public:
    GpxExporter(const SessionPtr& session, QIODevice* outputStream) : session_(session), outputStream_(outputStream) {}
    const SessionPtr& session() const { return session_; }
    QIODevice* outputStream() const { return outputStream_; }
    void exportGpx();
    void export_() { exportGpx(); }

private:
    SessionPtr session_;
    QIODevice* outputStream_;
};

}  // namespace fr::exporters
