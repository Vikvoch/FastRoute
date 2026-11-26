// Port of QuickRoute.BusinessEntities.Importers.SupportedImportFormatManager.
//
// Extensibility (FastRoute): core does not depend on src/devices. Device readers register their
// importers at application startup, before the first call to getSupportedGPSDevices():
//
//   SupportedImportFormatManager::registerGPSDevice([] { return std::make_shared<GarminForerunnerUSBImporter>(); });
//   SupportedImportFormatManager::registerGPSDevice([] { return std::make_shared<GlobalSatGH615MImporter>(); });
//   SupportedImportFormatManager::registerGPSDevice([] { return std::make_shared<JJConnectRegistratorSEImporter>(); });
//
// Registered devices are listed first (in registration order - the original order is Forerunner,
// GH615M, JJConnect), followed by the built-in Garmin ANT Agent and Polar ProTrainer importers.
// Additional route file formats can be added with registerRouteFileFormat(); they are appended after
// the built-in formats.
//
// Route file formats (getSupportedRouteFileFormats()):
//   [0]  "All supported route files" - dispatches on the file extension to the formats below
//   [1.] GPX, QuickRoute, FIT, TCX, FRWD, Navilock (original order), then KML/KMZ, IGC, NMEA, Suunto,
//        PWX (new formats), then registered formats.
// Every route file importer (except QuickRoute documents) transparently accepts a gzip-compressed
// variant (*.gpx.gz etc., see CompressedRouteFileImporter); the filters list these patterns too.
// The list index matches the filter index of a file dialog built from the fileFilter() strings.
#pragma once

#include "core/Event.h"
#include "core/importers/FileFormat.h"
#include "core/importers/GPSDevice.h"
#include "core/importers/IGPSDeviceImporter.h"
#include "core/importers/IRouteFileImporter.h"
#include "core/importers/ImportersFwd.h"
#include "core/importers/RouteFileFormat.h"

#include <QString>

#include <functional>
#include <vector>

namespace fr::importers {

class SupportedImportFormatManager {
public:
    using GPSDeviceImporterFactory = std::function<IGPSDeviceImporterPtr()>;
    using RouteFileFormatFactory = std::function<RouteFileFormatPtr()>;

    // C# delegates RefreshProgressDelegate(string message, int percent) / RefreshCompletedDelegate().
    // NOTE: raised on the refresh worker thread (like the original); UI code must marshal to the GUI thread
    // (e.g. QMetaObject::invokeMethod(widget, ..., Qt::QueuedConnection)).
    static Event<const QString&, int>& refreshProgressChanged();
    static Event<>& refreshCompleted();

    static std::vector<GPSDevicePtr> getSupportedGPSDevices();
    static std::vector<RouteFileFormatPtr> getSupportedRouteFileFormats();
    static std::vector<FileFormatPtr> getSupportedMapFileFormats();

    static std::vector<GPSDevicePtr> searchForGPSDevices();
    static std::vector<GPSDevicePtr> searchForGPSDevices(const std::vector<GPSDevicePtr>& devicesToSearchFor);

    static void stopRefreshThread();
    static void startRefreshGPSDevices();

    // FastRoute: registration API (see top of file).
    static void registerGPSDevice(const GPSDeviceImporterFactory& factory);
    static void registerRouteFileFormat(const RouteFileFormatFactory& factory);
    static void clearRegistrations();

    // FastRoute: finds the format (excluding the "All supported route files" entry) whose extensions match
    // fileName (a trailing .gz is allowed). Returns nullptr if none matches.
    static RouteFileFormatPtr findRouteFileFormat(const QString& fileName, const std::vector<RouteFileFormatPtr>& formats);
    static RouteFileFormatPtr findRouteFileFormat(const QString& fileName);

    // FastRoute: the route file formats without the leading "All supported route files" entry.
    static std::vector<RouteFileFormatPtr> getIndividualRouteFileFormats();

private:
    static void refreshGPSDevices();
    static QString getProgramFilesPath();
};

}  // namespace fr::importers
