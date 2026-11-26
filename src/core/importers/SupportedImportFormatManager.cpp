#include "core/importers/SupportedImportFormatManager.h"

#include "core/Strings.h"
#include "core/importers/AllSupportedRouteFilesImporter.h"
#include "core/importers/CompressedFile.h"
#include "core/importers/CompressedRouteFileImporter.h"
#include "core/importers/FITImporter.h"
#include "core/importers/FRWDImporter.h"
#include "core/importers/GPXImporter.h"
#include "core/importers/GarminANTAgentImporter.h"
#include "core/importers/NavilockImporter.h"
#include "core/importers/PolarProTrainerImporter.h"
#include "core/importers/QuickRouteImporter.h"
#include "core/importers/TCXImporter.h"

#if __has_include("core/importers/KmlImporter.h")
#include "core/importers/KmlImporter.h"
#define FR_HAVE_KML_IMPORTER 1
#endif
#if __has_include("core/importers/IgcImporter.h")
#include "core/importers/IgcImporter.h"
#define FR_HAVE_IGC_IMPORTER 1
#endif
#if __has_include("core/importers/NmeaImporter.h")
#include "core/importers/NmeaImporter.h"
#define FR_HAVE_NMEA_IMPORTER 1
#endif
#if __has_include("core/importers/SuuntoSmlImporter.h")
#include "core/importers/SuuntoSmlImporter.h"
#define FR_HAVE_SUUNTO_IMPORTER 1
#endif
#if __has_include("core/importers/PwxImporter.h")
#include "core/importers/PwxImporter.h"
#define FR_HAVE_PWX_IMPORTER 1
#endif

#include <QCoreApplication>
#include <QDir>

#include <atomic>
#include <mutex>
#include <thread>

namespace fr::importers {

namespace {

struct Registry {
    std::mutex mutex;
    std::vector<SupportedImportFormatManager::GPSDeviceImporterFactory> gpsDevices;
    std::vector<SupportedImportFormatManager::RouteFileFormatFactory> routeFileFormats;
};
Registry& registry() {
    static Registry r;
    return r;
}

struct RefreshThread {
    std::mutex mutex;
    std::thread thread;
    std::atomic<bool> cancel{false};
    ~RefreshThread() {
        cancel = true;
        if (thread.joinable()) thread.join();
    }
};
RefreshThread& refreshThread() {
    static RefreshThread t;
    return t;
}

// "Gpx (*.gpx)|*.gpx" -> "Gpx (*.gpx; *.gpx.gz)|*.gpx;*.gpx.gz"
QString addGzVariants(const QString& filter) {
    const int index = filter.lastIndexOf('|');
    if (index < 0) return filter;
    QString description = filter.left(index);
    const QStringList patterns = filter.mid(index + 1).split(';', Qt::SkipEmptyParts);
    QStringList all;
    for (const QString& p : patterns) all << p.trimmed();
    for (const QString& p : patterns) all << p.trimmed() + QStringLiteral(".gz");
    const int paren = description.lastIndexOf('(');
    if (paren >= 0 && description.endsWith(')'))
        description = description.left(paren) + '(' + all.join(QStringLiteral("; ")) + ')';
    return description + '|' + all.join(';');
}

RouteFileFormatPtr gzFormat(const QString& filter, const IRouteFileImporterPtr& importer) {
    return std::make_shared<RouteFileFormat>(addGzVariants(filter), std::make_shared<CompressedRouteFileImporter>(importer));
}

QString env(const char* name) { return qEnvironmentVariable(name); }

}  // namespace

Event<const QString&, int>& SupportedImportFormatManager::refreshProgressChanged() {
    static Event<const QString&, int> e;
    return e;
}

Event<>& SupportedImportFormatManager::refreshCompleted() {
    static Event<> e;
    return e;
}

void SupportedImportFormatManager::registerGPSDevice(const GPSDeviceImporterFactory& factory) {
    std::lock_guard lock(registry().mutex);
    registry().gpsDevices.push_back(factory);
}

void SupportedImportFormatManager::registerRouteFileFormat(const RouteFileFormatFactory& factory) {
    std::lock_guard lock(registry().mutex);
    registry().routeFileFormats.push_back(factory);
}

void SupportedImportFormatManager::clearRegistrations() {
    std::lock_guard lock(registry().mutex);
    registry().gpsDevices.clear();
    registry().routeFileFormats.clear();
}

std::vector<GPSDevicePtr> SupportedImportFormatManager::getSupportedGPSDevices() {
    std::vector<GPSDevicePtr> list;
    {
        std::lock_guard lock(registry().mutex);
        // Device readers from src/devices (Garmin Forerunner USB, GlobalSat GH-615M, JJ-Connect Registrator SE).
        for (const auto& factory : registry().gpsDevices)
            if (auto importer = factory()) list.push_back(std::make_shared<GPSDevice>(importer));
    }
    auto garminANTAgentImporter = std::make_shared<GarminANTAgentImporter>();
    garminANTAgentImporter->setPath(QDir::toNativeSeparators(env("APPDATA") + QStringLiteral("\\GARMIN\\Devices\\")));
    list.push_back(std::make_shared<GPSDevice>(garminANTAgentImporter));
    auto polarProTrainerImporter = std::make_shared<PolarProTrainerImporter>();
    polarProTrainerImporter->setPaths({getProgramFilesPath() + QStringLiteral("\\Polar\\Polar ProTrainer\\"),
                                       env("LOCALAPPDATA") + QStringLiteral("\\VirtualStore\\Program Files\\Polar\\Polar ProTrainer\\")});
    list.push_back(std::make_shared<GPSDevice>(polarProTrainerImporter));
    return list;
}

std::vector<RouteFileFormatPtr> SupportedImportFormatManager::getIndividualRouteFileFormats() {
    std::vector<RouteFileFormatPtr> list;
    // Original formats (original order).
    list.push_back(gzFormat(Strings::FileFilter_GpxFiles(), std::make_shared<GPXImporter>()));
    list.push_back(std::make_shared<RouteFileFormat>(Strings::FileFilter_AllQuickRouteFiles(), std::make_shared<QuickRouteImporter>()));
    list.push_back(gzFormat(Strings::FileFilter_FitFiles(), std::make_shared<FITImporter>()));
    list.push_back(gzFormat(Strings::FileFilter_TcxFiles(), std::make_shared<TCXImporter>()));
    list.push_back(gzFormat(Strings::FileFilter_FrwdTxtFiles(), std::make_shared<FRWDImporter>()));
    list.push_back(gzFormat(Strings::FileFilter_NavilockActFiles(), std::make_shared<NavilockImporter>()));
    // FastRoute: additional formats.
#ifdef FR_HAVE_KML_IMPORTER
    list.push_back(gzFormat(QStringLiteral("KML/KMZ (*.kml; *.kmz)|*.kml;*.kmz"), std::make_shared<KmlImporter>()));
#endif
#ifdef FR_HAVE_IGC_IMPORTER
    list.push_back(gzFormat(QStringLiteral("IGC flight recorder files (*.igc)|*.igc"), std::make_shared<IgcImporter>()));
#endif
#ifdef FR_HAVE_NMEA_IMPORTER
    list.push_back(gzFormat(QStringLiteral("NMEA 0183 logs (*.nmea; *.nma; *.log)|*.nmea;*.nma;*.log"), std::make_shared<NmeaImporter>()));
#endif
#ifdef FR_HAVE_SUUNTO_IMPORTER
    list.push_back(gzFormat(QStringLiteral("Suunto logs (*.sml; *.xml)|*.sml;*.xml"), std::make_shared<SuuntoSmlImporter>()));
#endif
#ifdef FR_HAVE_PWX_IMPORTER
    list.push_back(gzFormat(QStringLiteral("TrainingPeaks PWX (*.pwx)|*.pwx"), std::make_shared<PwxImporter>()));
#endif
    std::lock_guard lock(registry().mutex);
    for (const auto& factory : registry().routeFileFormats)
        if (auto format = factory()) list.push_back(format);
    return list;
}

std::vector<RouteFileFormatPtr> SupportedImportFormatManager::getSupportedRouteFileFormats() {
    std::vector<RouteFileFormatPtr> individual = getIndividualRouteFileFormats();
    QStringList patterns;
    for (const auto& format : individual) {
        const QString& filter = format->fileFilter();
        for (const QString& p : filter.mid(filter.lastIndexOf('|') + 1).split(';', Qt::SkipEmptyParts))
            if (!patterns.contains(p.trimmed(), Qt::CaseInsensitive)) patterns << p.trimmed();
    }
    const QString allFilter = QCoreApplication::translate("SupportedImportFormatManager", "All supported route files") + QStringLiteral(" (") +
                              patterns.join(QStringLiteral("; ")) + QStringLiteral(")|") + patterns.join(';');
    std::vector<RouteFileFormatPtr> list;
    list.push_back(std::make_shared<RouteFileFormat>(allFilter, std::make_shared<AllSupportedRouteFilesImporter>(individual)));
    list.insert(list.end(), individual.begin(), individual.end());
    return list;
}

RouteFileFormatPtr SupportedImportFormatManager::findRouteFileFormat(const QString& fileName, const std::vector<RouteFileFormatPtr>& formats) {
    const QString stripped = CompressedFile::stripGzExtension(fileName);
    for (const auto& format : formats) {
        if (std::dynamic_pointer_cast<AllSupportedRouteFilesImporter>(format->importer())) continue;
        if (format->matches(fileName) || format->matches(stripped)) return format;
    }
    return nullptr;
}

RouteFileFormatPtr SupportedImportFormatManager::findRouteFileFormat(const QString& fileName) {
    return findRouteFileFormat(fileName, getIndividualRouteFileFormats());
}

std::vector<FileFormatPtr> SupportedImportFormatManager::getSupportedMapFileFormats() {
    return {std::make_shared<FileFormat>(Strings::FileFilter_ImageFiles()), std::make_shared<FileFormat>(Strings::FileFilter_QuickRouteFiles()),
            std::make_shared<FileFormat>(Strings::FileFilter_KmzFiles())};
}

std::vector<GPSDevicePtr> SupportedImportFormatManager::searchForGPSDevices() { return searchForGPSDevices(getSupportedGPSDevices()); }

std::vector<GPSDevicePtr> SupportedImportFormatManager::searchForGPSDevices(const std::vector<GPSDevicePtr>& devicesToSearchFor) {
    std::vector<GPSDevicePtr> list;
    for (const auto& item : devicesToSearchFor)
        if (item->importer()->isConnected() || item->importer()->cachedDataExists()) list.push_back(item);
    return list;
}

void SupportedImportFormatManager::stopRefreshThread() {
    // Thread.Abort is not available: request cancellation (checked between devices) and wait.
    auto& t = refreshThread();
    std::lock_guard lock(t.mutex);
    t.cancel = true;
    if (t.thread.joinable()) {
        if (t.thread.get_id() == std::this_thread::get_id())
            t.thread.detach();
        else
            t.thread.join();
    }
}

void SupportedImportFormatManager::startRefreshGPSDevices() {
    stopRefreshThread();
    auto& t = refreshThread();
    std::lock_guard lock(t.mutex);
    t.cancel = false;
    t.thread = std::thread([] { refreshGPSDevices(); });
}

void SupportedImportFormatManager::refreshGPSDevices() {
    const std::vector<GPSDevicePtr> supportedGPSDevices = getSupportedGPSDevices();
    const int count = static_cast<int>(supportedGPSDevices.size());
    for (int i = 0; i < count; i++) {
        if (refreshThread().cancel) return;
        float percent = static_cast<float>(i) / static_cast<float>(count) * 100.0f;
        if (percent > 100.0f) percent = 100.0f;
        refreshProgressChanged()(QStringLiteral("Looking for supported devices... (%1/%2)").arg(i).arg(count), static_cast<int>(percent));
        supportedGPSDevices[static_cast<size_t>(i)]->importer()->refresh();
    }
    if (refreshThread().cancel) return;
    refreshCompleted()();
}

QString SupportedImportFormatManager::getProgramFilesPath() {
    if (sizeof(void*) == 8 || !env("PROCESSOR_ARCHITEW6432").isEmpty()) return env("ProgramFiles(x86)");
    return env("ProgramFiles");
}

}  // namespace fr::importers
