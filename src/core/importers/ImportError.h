// Port of QuickRoute.BusinessEntities.Importers.ImportError.
#pragma once

namespace fr::importers {

enum class ImportError : int { Succeeded = 0, Unknown, NoWaypointTimes, NoWaypoints };

}  // namespace fr::importers
