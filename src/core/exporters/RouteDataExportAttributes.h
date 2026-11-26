// Port of QuickRoute.BusinessEntities.Exporters.RouteDataExportAttributes.
#pragma once

namespace fr::exporters {

enum class RouteDataExportAttributes : int { None = 0, Time = 1, Longitude = 2, Latitude = 4, PixelX = 8, PixelY = 0x10, ElapsedTime = 0x20, Distance = 0x40, Pace = 0x80, Speed = 0x100, DirectionDeviation = 0x200, Altitude = 0x400, HeartRate = 0x800 };

}  // namespace fr::exporters
