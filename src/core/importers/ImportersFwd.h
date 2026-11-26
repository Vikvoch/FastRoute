// Forward declarations and shared_ptr aliases for fr::importers reference types.
#pragma once

#include <memory>

namespace fr::importers {

class ImportResult;
class IRouteImporter;
class IRouteFileImporter;
class IGPSDeviceImporter;
class FileFormat;
class RouteFileFormat;
class GPSDevice;
class GPXImporter;
class TCXImporter;
class FITImporter;
class FRWDImporter;
class NavilockImporter;
class QuickRouteImporter;
class PolarHRMImporter;
class PolarProTrainerImporter;
class PolarPerson;
class PolarSession;
class GarminANTAgentImporter;
class ANTDevice;
class HistoryItem;
class AllSupportedRouteFilesImporter;
class CompressedRouteFileImporter;

using ImportResultPtr = std::shared_ptr<ImportResult>;
using IRouteImporterPtr = std::shared_ptr<IRouteImporter>;
using IRouteFileImporterPtr = std::shared_ptr<IRouteFileImporter>;
using IGPSDeviceImporterPtr = std::shared_ptr<IGPSDeviceImporter>;
using FileFormatPtr = std::shared_ptr<FileFormat>;
using RouteFileFormatPtr = std::shared_ptr<RouteFileFormat>;
using GPSDevicePtr = std::shared_ptr<GPSDevice>;
using GPXImporterPtr = std::shared_ptr<GPXImporter>;
using TCXImporterPtr = std::shared_ptr<TCXImporter>;
using FITImporterPtr = std::shared_ptr<FITImporter>;
using FRWDImporterPtr = std::shared_ptr<FRWDImporter>;
using NavilockImporterPtr = std::shared_ptr<NavilockImporter>;
using QuickRouteImporterPtr = std::shared_ptr<QuickRouteImporter>;
using PolarHRMImporterPtr = std::shared_ptr<PolarHRMImporter>;
using PolarProTrainerImporterPtr = std::shared_ptr<PolarProTrainerImporter>;
using PolarPersonPtr = std::shared_ptr<PolarPerson>;
using PolarSessionPtr = std::shared_ptr<PolarSession>;
using GarminANTAgentImporterPtr = std::shared_ptr<GarminANTAgentImporter>;
using ANTDevicePtr = std::shared_ptr<ANTDevice>;
using HistoryItemPtr = std::shared_ptr<HistoryItem>;
using AllSupportedRouteFilesImporterPtr = std::shared_ptr<AllSupportedRouteFilesImporter>;
using CompressedRouteFileImporterPtr = std::shared_ptr<CompressedRouteFileImporter>;

}  // namespace fr::importers
