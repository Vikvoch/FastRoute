#include "core/Document.h"

#include "core/ApplicationSettings.h"
#include "core/ColorRange.h"
#include "core/ColorRangeIntervalSliderSettings.h"
#include "core/DocumentProperties.h"
#include "core/DocumentSettings.h"
#include "core/Gradient.h"
#include "core/Handle.h"
#include "core/HandleCollection.h"
#include "core/LapCollection.h"
#include "core/LapHistogramSettings.h"
#include "core/LinearAlgebraUtil.h"
#include "core/Map.h"
#include "core/MarkerType.h"
#include "core/Route.h"
#include "core/RouteAdjustmentManager.h"
#include "core/RouteLineSettings.h"
#include "core/Session.h"
#include "core/SessionCollection.h"
#include "core/SessionSettings.h"
#include "core/Transformation.h"
#include "core/Waypoint.h"
#include "io/DocumentIO.h"
#include "io/ImageLoader.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPainter>
#include <QUrl>
#include <QVersionNumber>
#include <QXmlStreamReader>

#include <algorithm>
#include <cmath>

namespace fr {

namespace {

// CommonUtil.GetDownloadedFileName: downloads http(s) URLs to a temporary file.
QString getDownloadedFileName(const QString& fileName) {
    if (!fileName.startsWith(QStringLiteral("http"))) return fileName;
    const QByteArray data = detail::downloadUrl(fileName);
    const QString tempPath = QDir::temp().filePath(QStringLiteral("FastRoute/Temp"));
    QDir().mkpath(tempPath);
    QString name = QFileInfo(QUrl(fileName).path()).fileName();
    if (name.isEmpty()) name = QStringLiteral("download");
    static const QString invalidChars = QStringLiteral("<>:\"/\\|?*");
    for (const QChar c : invalidChars) name.remove(c);
    QString path = QDir(tempPath).filePath(name);
    for (int i = 1; QFile::exists(path); i++) {
        const QFileInfo info(name);
        path = QDir(tempPath).filePath(info.completeBaseName() + QStringLiteral(" (%1)").arg(i) +
                                       (info.suffix().isEmpty() ? QString() : QStringLiteral(".") + info.suffix()));
    }
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) throw Exception(file.errorString());
    file.write(data);
    return path;
}

bool startsWithBytes(const QByteArray& data, qsizetype offset, const QByteArray& expected) {
    return data.size() >= offset + expected.size() && data.mid(offset, expected.size()) == expected;
}

// double.Parse with the current culture (falls back to the invariant culture).
double parseDouble(const QString& s) {
    bool ok = false;
    double v = QLocale().toDouble(s.trimmed(), &ok);
    if (!ok) v = QLocale::c().toDouble(s.trimmed(), &ok);
    if (!ok) throw Exception(QStringLiteral("Input string was not in a correct format."));
    return v;
}

DateTime parseDateTime(const QString& s) {
    if (auto dt = DateTime::parseIso(s)) return *dt;
    QDateTime qdt = QLocale().toDateTime(s, QLocale::ShortFormat);
    if (!qdt.isValid()) qdt = QLocale().toDateTime(s, QLocale::LongFormat);
    if (!qdt.isValid()) throw Exception(QStringLiteral("String was not recognized as a valid DateTime."));
    return DateTime::fromQDateTime(qdt);
}

}  // namespace

Document::Document() : sessions_(std::make_shared<SessionCollection>()) {}

Document::Document(const MapPtr& map, const DocumentSettingsPtr& settings) : sessions_(std::make_shared<SessionCollection>()) {
    setMap(map);
    setSettings(settings);
}

Document::Document(const MapPtr& map, const RoutePtr& route, const LapCollectionPtr& laps, const DocumentSettingsPtr& settings)
    : Document(map, route, laps, GeneralMatrix(), settings) {}

Document::Document(const MapPtr& map, const RoutePtr& route, const LapCollectionPtr& laps, const GeneralMatrix& initialTransformationMatrix,
                   const DocumentSettingsPtr& settings)
    : Document(map, route, laps, initialTransformationMatrix, std::nullopt, settings) {}

Document::Document(const MapPtr& map, const RoutePtr& route, const LapCollectionPtr& laps, const GeneralMatrix& initialTransformationMatrix,
                   const std::optional<LongLat>& projectionOrigin, const DocumentSettingsPtr& settings)
    : sessions_(std::make_shared<SessionCollection>()) {
    setMap(map);
    sessions_->add(std::make_shared<Session>(route, laps, map->image().size(), initialTransformationMatrix, projectionOrigin,
                                             settings->defaultSessionSettings()));
    settings_ = settings;
    updateDocumentToCurrentVersion(*this);
}

void Document::setMap(const MapPtr& v) {
    map_ = v;
    mapChanged();
}

bool Document::fitsAdjustment(const Map& map) const {
    const QSize before = map_->image().size(), after = map.image().size();
    const double ratio = static_cast<double>(after.width()) * before.height() / (static_cast<double>(after.height()) * before.width());
    return std::abs(ratio - 1.0) < 0.01;
}

void Document::replaceMap(const MapPtr& map, const TransformationPtr& transformation) {
    const bool fits = fitsAdjustment(*map);
    const double scale = static_cast<double>(map->image().width()) / map_->image().width();
    const bool georeferenced = transformation && !transformation->transformationMatrix().isNull();
    const auto scaled = [scale](GeneralMatrix m) {
        for (int row = 0; row < 2; row++)
            for (int column = 0; column < 3; column++) m(row, column) *= scale;
        return m;
    };
    for (const auto& session : *sessions_) {
        HandleCollection& handles = session->handleCollection();
        if (fits && (!handles.empty() || !georeferenced)) {
            session->setInitialTransformationMatrix(scaled(session->initialTransformationMatrix()));
            for (const auto& handle : handles) {
                handle->setLocation(handle->location() * scale);
                handle->setTransformationMatrix(scaled(handle->transformationMatrix()));
            }
        } else {
            handles.clear();
            if (georeferenced) session->setProjectionOrigin(transformation->projectionOrigin());
            session->setInitialTransformationMatrix(
                georeferenced ? transformation->transformationMatrix()
                              : RouteAdjustmentManager::createInitialTransformationMatrix(*session->route(), map->image().size(), session->projectionOrigin()));
        }
        session->createAdjustedRoute();
    }
    setMap(map);
}

SessionPtr Document::replaceRoute(const SessionPtr& session, const RoutePtr& route, const LapCollectionPtr& laps) {
    const TransformationPtr current = session->calculateAverageTransformation();
    // The average needs two handles.
    if (session->handles().size() == 1) current->setTransformationMatrix(session->handles()[0]->transformationMatrix());
    const PointD start = LinearAlgebraUtil::transform(route->firstWaypoint()->longLat().project(current->projectionOrigin()), current->transformationMatrix());
    const QSize size = map_->image().size();
    const bool onMap = start.x >= 0.0 && start.y >= 0.0 && start.x < size.width() && start.y < size.height();
    const auto result = std::make_shared<Session>(route, laps, size, onMap ? current->transformationMatrix() : GeneralMatrix(),
                                                  onMap ? std::optional<LongLat>(current->projectionOrigin()) : std::nullopt, session->settings());
    result->setSessionInfo(session->sessionInfo());
    std::replace(sessions_->begin(), sessions_->end(), session, result);
    return result;
}

void Document::setSettings(const DocumentSettingsPtr& v) {
    settings_ = v;
    for (const auto& session : *sessions_) session->setSettings(settings_->defaultSessionSettings()->copy());
}

DocumentPropertiesPtr Document::properties() const {
    if (properties_) return properties_;
    auto properties = std::make_shared<DocumentProperties>();
    // Path.GetFileNameWithoutExtension(null) is null.
    properties->setName(fileName_.isNull() ? QString() : QFileInfo(fileName_).completeBaseName());
    if (properties->name().isNull() && sessions_->count() > 0 && (*sessions_)[0]->route()->firstWaypoint()) {
        const DateTime time = (*sessions_)[0]->route()->firstWaypoint()->time().toLocalTime();
        properties->setName(time.toLongDateString() + QStringLiteral(" ") + time.toShortTimeString());
    }
    return properties;
}

void Document::save(const QString& fileName) {
    fileFormat_ = QuickRouteFileFormat::Qrt;
    io::saveQrt(*this, fileName);
    fileName_ = fileName;
}

void Document::initialize() {
    for (const auto& session : *sessions_) session->initialize(true);
}

QImage Document::createMapImage(double zoom) const {
    const QSize size = getMapImageSize(zoom);
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);  // InterpolationMode.HighQualityBicubic
    painter.drawImage(QRect(QPoint(0, 0), size), map_->image(), QRect(QPoint(0, 0), map_->image().size()));
    return image;
}

void Document::drawRoutes(const std::vector<SessionPtr>& sessionsToDraw, double zoom, QPainter& painter, const QImage& mapImage,
                          RouteDrawingMode mode, WaypointAttribute colorCodingAttribute,
                          std::optional<WaypointAttribute> secondaryColorCodingAttribute, const SessionSettingsPtr& sessionSettings,
                          std::optional<double> lineZoom) const {
    painter.setClipRect(QRect(0, 0, mapImage.width(), mapImage.height()));
    painter.drawImage(QPoint(0, 0), mapImage);
    for (const auto& session : sessionsToDraw)
        session->drawRoute(zoom, painter, mode, colorCodingAttribute, secondaryColorCodingAttribute, sessionSettings, lineZoom);
}

QSize Document::calculateImageForExportSize(double zoomValue) const {
    const QSize size = getMapImageSize(zoomValue);
    return QSize(size.width() + 2 * exportImageBorderWidth, size.height() + 3 * exportImageBorderWidth + exportImageHeaderHeight);
}

QImage Document::createMapAndRouteImage(bool showMap, double zoomValue, const SessionCollection& sessionsToDraw,
                                        WaypointAttribute colorCodingAttribute, std::optional<WaypointAttribute> secondaryColorCodingAttribute,
                                        RouteDrawingMode mode, const SessionSettingsPtr& sessionSettings) const {
    QImage mapImage;
    if (showMap) {
        mapImage = createMapImage(zoomValue);
    } else {
        mapImage = QImage(getMapImageSize(zoomValue), QImage::Format_ARGB32_Premultiplied);
        mapImage.fill(Qt::transparent);
    }
    if (mode == RouteDrawingMode::None) return mapImage;
    QImage result(mapImage.size(), QImage::Format_ARGB32_Premultiplied);
    result.fill(Qt::transparent);
    QPainter painter(&result);
    painter.setRenderHint(QPainter::Antialiasing);  // SmoothingMode.AntiAlias
    std::vector<SessionPtr> sessions(sessionsToDraw.begin(), sessionsToDraw.end());
    drawRoutes(sessions, zoomValue, painter, mapImage, mode, colorCodingAttribute, secondaryColorCodingAttribute, sessionSettings);
    painter.end();
    return result;
}

QImage Document::createMapAndRouteImage(bool /*showRouteLine*/, double zoomValue, const SessionPtr& sessionToDraw,
                                        const std::vector<int>& legsToDraw, double frameWidth, WaypointAttribute colorCodingAttribute,
                                        std::optional<WaypointAttribute> secondaryColorCodingAttribute, RouteDrawingMode mode,
                                        const SessionSettingsPtr& sessionSettings) const {
    RectangleD frame = getFrame(zoomValue, *sessionToDraw, legsToDraw, frameWidth, colorCodingAttribute, mode);
    SessionCollection sessions;
    sessions.add(sessionToDraw);
    // Like the original, the map is always shown here.
    const QImage image = createMapAndRouteImage(true, zoomValue, sessions, colorCodingAttribute, secondaryColorCodingAttribute, mode, sessionSettings);
    adjustFrameToImage(frame, image);
    const int left = static_cast<int>(std::nearbyint(std::floor(frame.left())));
    const int top = static_cast<int>(std::nearbyint(std::floor(frame.top())));
    QImage result(static_cast<int>(std::nearbyint(std::ceil(frame.right()) - std::floor(frame.left()))),
                  static_cast<int>(std::nearbyint(std::ceil(frame.bottom()) - std::floor(frame.top()))), QImage::Format_ARGB32_Premultiplied);
    result.fill(Qt::transparent);
    QPainter painter(&result);
    painter.drawImage(QPoint(-left, -top), image);
    painter.end();
    return result;
}

std::vector<LongLat> Document::getImageCornersLongLat(const QRect& imageBounds, const QRect& mapBounds, double zoomValue) const {
    // System.Drawing.Rectangle Right/Bottom are x + width / y + height.
    const auto right = [](const QRect& r) { return r.x() + r.width(); };
    const auto bottom = [](const QRect& r) { return r.y() + r.height(); };
    const PointD lowerLeft = PointD(0.0, map_->image().height()) +
                             PointD(imageBounds.left() - mapBounds.left(), bottom(imageBounds) - bottom(mapBounds)) / zoomValue;
    const PointD upperRight =
        PointD(map_->image().width(), 0.0) + PointD(right(imageBounds) - right(mapBounds), imageBounds.top() - mapBounds.top()) / zoomValue;
    const PointD lowerRight(upperRight.x, lowerLeft.y);
    const PointD upperLeft(lowerLeft.x, upperRight.y);
    const GeneralMatrix inverse = sessions_->calculateAverageTransformation()->transformationMatrix().inverse();
    return {getLongLatForMapImagePosition(lowerLeft, inverse), getLongLatForMapImagePosition(upperLeft, inverse),
            getLongLatForMapImagePosition(upperRight, inverse), getLongLatForMapImagePosition(lowerRight, inverse)};
}

std::vector<LongLat> Document::getMapCornersLongLat() const {
    const PointD lowerLeft(0.0, map_->image().height());
    const PointD upperRight(map_->image().width(), 0.0);
    const PointD lowerRight(upperRight.x, lowerLeft.y);
    const PointD upperLeft(lowerLeft.x, upperRight.y);
    const GeneralMatrix inverse = sessions_->calculateAverageTransformation()->transformationMatrix().inverse();
    return {getLongLatForMapImagePosition(lowerLeft, inverse), getLongLatForMapImagePosition(upperLeft, inverse),
            getLongLatForMapImagePosition(upperRight, inverse), getLongLatForMapImagePosition(lowerRight, inverse)};
}

LongLat Document::getLongLatForMapImagePosition(const PointD& mapImagePosition, const GeneralMatrix& averageTransformationMatrixInverse) const {
    const PointD coordinate = LinearAlgebraUtil::transform(mapImagePosition, averageTransformationMatrixInverse);
    // FastRoute: the original throws a NullReferenceException when the document has no projection origin.
    if (!projectionOrigin_) throw Exception(QStringLiteral("The document has no projection origin."));
    return LongLat::deproject(coordinate, *projectionOrigin_);
}

void Document::updateDocumentToCurrentVersion(Document& doc) {
    const SessionSettings::RouteLineSettingsMap defaults = SessionSettings::createDefaultRouteLineSettingsCollection();
    for (const auto& session : *doc.sessions_) {
        for (const auto& [attribute, routeLineSettings] : session->settings()->routeLineSettingsCollection()) {
            if (routeLineSettings->monochromeColor() == colorFromArgb(0, 0, 0, 0)) {
                routeLineSettings->setMonochromeColor(routeLineSettings->colorRange()->gradient()->getColor(1.0));
                routeLineSettings->setMonochromeWidth(routeLineSettings->width());
            }
        }
    }
    DocumentSettings& settings = *doc.settings();
    const auto addMissingDocumentSettings = [&](WaypointAttribute attribute) {
        if (!settings.colorRangeIntervalSliderSettings().contains(attribute))
            settings.colorRangeIntervalSliderSettings()[attribute] = DocumentSettings::createDefaultColorRangeIntervalSliderSettings().at(attribute);
        if (!settings.lapHistogramSettings().contains(attribute))
            settings.lapHistogramSettings()[attribute] = DocumentSettings::createDefaultLapHistogramSettings().at(attribute);
    };
    const auto addMissingRouteLineSettings = [&](WaypointAttribute attribute) {
        for (const auto& session : *doc.sessions_) {
            auto& collection = session->settings()->routeLineSettingsCollection();
            // Like the original, all sessions share the same default RouteLineSettings object.
            if (!collection.contains(attribute)) collection[attribute] = defaults.at(attribute);
        }
    };
    addMissingDocumentSettings(WaypointAttribute::Speed);
    addMissingRouteLineSettings(WaypointAttribute::Speed);
    addMissingDocumentSettings(WaypointAttribute::DirectionDeviationToNextLap);
    addMissingRouteLineSettings(WaypointAttribute::DirectionDeviationToNextLap);
    for (const auto& session : *doc.sessions_)
        if (session->settings()->circleTimeRadius() == 0.0) session->settings()->setCircleTimeRadius(45.0);
    addMissingDocumentSettings(WaypointAttribute::MapReadingDuration);
    if (!settings.defaultSessionSettings()->smoothingIntervals().contains(WaypointAttribute::MapReadingDuration))
        settings.defaultSessionSettings()->smoothingIntervals()[WaypointAttribute::MapReadingDuration] = Interval(0.0, 0.0);
    addMissingRouteLineSettings(WaypointAttribute::MapReadingDuration);
}

void Document::adjustFrameToImage(RectangleD& frame, const QImage& image) {
    if (frame.left() < 0.0) {
        frame.setWidth(frame.width() + frame.left());
        frame.setLeft(0.0);
    }
    if (frame.top() < 0.0) {
        frame.setHeight(frame.height() + frame.top());
        frame.setTop(0.0);
    }
    if (frame.right() > static_cast<double>(image.width())) frame.setWidth(frame.width() - (frame.right() - image.width()));
    if (frame.bottom() > static_cast<double>(image.height())) frame.setHeight(frame.height() - (frame.bottom() - image.height()));
}

RectangleD Document::getFrame(double zoomValue, const Session& sessionToDraw, const std::vector<int>& legsToDraw, double frameWidth,
                              WaypointAttribute colorCodingAttribute, RouteDrawingMode mode) {
    const std::vector<PointD> locations = sessionToDraw.getAdjustedWaypointLocations(legsToDraw);
    const RouteLineSettingsPtr& routeLineSettings = sessionToDraw.settings()->routeLineSettingsCollection().at(colorCodingAttribute);
    double halfLineWidth = 0.0;
    switch (mode) {
        case RouteDrawingMode::Simple: halfLineWidth = routeLineSettings->monochromeWidth() / 2.0; break;
        case RouteDrawingMode::Extended:
            halfLineWidth =
                (routeLineSettings->width() + (routeLineSettings->maskVisible() ? (2.0 * routeLineSettings->maskWidth()) : 0.0)) / 2.0;
            break;
        case RouteDrawingMode::None: halfLineWidth = 0.0; break;
    }
    const PointD& first = locations.at(0);
    double minX = zoomValue * (first.x - halfLineWidth);
    double maxX = zoomValue * (first.x + halfLineWidth);
    double minY = zoomValue * (first.y - halfLineWidth);
    double maxY = zoomValue * (first.y + halfLineWidth);
    for (const PointD& location : locations) {
        minX = std::min(minX, zoomValue * (location.x - halfLineWidth));
        maxX = std::max(maxX, zoomValue * (location.x + halfLineWidth));
        minY = std::min(minY, zoomValue * (location.y - halfLineWidth));
        maxY = std::max(maxY, zoomValue * (location.y + halfLineWidth));
    }
    const double size = std::max(maxX - minX, maxY - minY);
    return RectangleD(PointD(minX - frameWidth * size, minY - frameWidth * size),
                      SizeD(maxX - minX + 2.0 * frameWidth * size, maxY - minY + 2.0 * frameWidth * size));
}

QSize Document::getMapImageSize(double zoomValue) const {
    return QSize(static_cast<int>(zoomValue * map_->image().width()), static_cast<int>(zoomValue * map_->image().height()));
}

QString Document::getVersionString() {
    // The original returns the assembly version (Major.Minor[.Build]); FastRoute uses the application version.
    QVersionNumber version = QVersionNumber::fromString(QCoreApplication::applicationVersion());
    if (version.isNull()) version = QVersionNumber(1, 0);
    return QString::number(version.majorVersion()) + QStringLiteral(".") + QString::number(version.minorVersion()) +
           ((version.microVersion() > 0) ? (QStringLiteral(".") + QString::number(version.microVersion())) : QString());
}

DocumentPtr Document::open(const QString& fileName) { return open(fileName, std::make_shared<DocumentSettings>()); }

DocumentPtr Document::open(const QString& fileName, const DocumentSettingsPtr& defaultSettings) {
    const QString localFileName = getDownloadedFileName(fileName);
    switch (getFileFormat(localFileName)) {
        case QuickRouteFileFormat::Qrt: return openFromQrt(localFileName);
        case QuickRouteFileFormat::Jpeg: return openFromJpeg(localFileName, defaultSettings);
        case QuickRouteFileFormat::Xml: return openFromXml(localFileName, defaultSettings);
        default: return nullptr;
    }
}

QuickRouteFileFormat Document::getFileFormat(const QString& fileName) {
    QFile file(fileName);
    if (!file.open(QIODevice::ReadOnly)) throw Exception(file.errorString());
    const QByteArray head = file.read(300);
    const qint64 length = file.size();
    if (length >= 11) {
        // JFIF JPEG: FF D8 FF E0 ?? ?? "JFIF\0"
        if (startsWithBytes(head, 0, QByteArray("\xFF\xD8\xFF\xE0", 4)) && startsWithBytes(head, 6, QByteArray("JFIF\0", 5)))
            return QuickRouteFileFormat::Jpeg;
    }
    // QuickRoute quirk: the original checks char[].ToString() (which is always "System.Char[]") for "<QuickRoute>" and
    // "<Route>", so XML documents are never detected here. Kept for fidelity; openFromXml can still be called directly.
    const QString charArrayToString = QStringLiteral("System.Char[]");
    if (charArrayToString.contains(QStringLiteral("<QuickRoute>")) && charArrayToString.contains(QStringLiteral("<Route>")))
        return QuickRouteFileFormat::Xml;
    if (length >= 16) {
        // .NET BinaryFormatter (NRBF) serialization header.
        static const char nrbfHeader[16] = {0, 1, 0, 0, 0, '\xFF', '\xFF', '\xFF', '\xFF', 1, 0, 0, 0, 0, 0, 0};
        if (startsWithBytes(head, 0, QByteArray(nrbfHeader, 16))) return QuickRouteFileFormat::Qrt;
    }
    return QuickRouteFileFormat::Unknown;
}

DocumentPtr Document::openFromQrt(const QString& fileName) {
    DocumentPtr document = io::openQrt(fileName);
    document->setFileName(fileName);
    document->setFileFormat(QuickRouteFileFormat::Qrt);
    document->initialize();
    updateDocumentToCurrentVersion(*document);
    return document;
}

DocumentPtr Document::openFromXml(const QString& fileName, const DocumentSettingsPtr& settings) {
    auto routeSegment = std::make_shared<RouteSegment>();
    HandleCollection handleCollection;
    MapPtr map;
    try {
        QFile file(fileName);
        if (!file.open(QIODevice::ReadOnly)) throw Exception(file.errorString());
        QXmlStreamReader reader(&file);
        const auto nextStartElement = [&reader]() {
            while (!reader.atEnd()) {
                reader.readNext();
                if (reader.isStartElement()) return true;
                if (reader.isEndElement()) return false;
            }
            return false;
        };
        if (!reader.readNextStartElement() || reader.name() != QLatin1String("QuickRoute")) throw Exception(QStringLiteral("QuickRoute element expected."));
        if (!reader.readNextStartElement() || reader.name() != QLatin1String("Route")) throw Exception(QStringLiteral("Route element expected."));
        // Waypoints: every child element of <Route>.
        while (nextStartElement()) {
            const QXmlStreamAttributes a = reader.attributes();
            auto waypoint = std::make_shared<Waypoint>();
            waypoint->setTime(parseDateTime(a.value(QLatin1String("time")).toString()));
            LongLat longLat;
            longLat.setLongitude(parseDouble(a.value(QLatin1String("longitude")).toString()));
            longLat.setLatitude(parseDouble(a.value(QLatin1String("latitude")).toString()));
            waypoint->setLongLat(longLat);
            waypoint->setAltitude(parseDouble(a.value(QLatin1String("altitude")).toString()));
            bool ok = false;
            const int heartRate = a.value(QLatin1String("heartRate")).toString().trimmed().toInt(&ok);
            if (!ok) throw Exception(QStringLiteral("Input string was not in a correct format."));
            waypoint->setHeartRate(heartRate);
            routeSegment->waypoints().push_back(waypoint);
            reader.skipCurrentElement();
        }
        if (!reader.readNextStartElement() || reader.name() != QLatin1String("Markers")) throw Exception(QStringLiteral("Markers element expected."));
        const IMarkerDrawerPtr handleDrawer = ApplicationSettings().defaultDocumentSettings()->defaultSessionSettings()->markerDrawers().at(MarkerType::Handle);
        while (nextStartElement()) {
            if (reader.name() != QLatin1String("Handle")) {
                reader.skipCurrentElement();
                continue;
            }
            auto handle = std::make_shared<Handle>();
            // 1st child: parameterized location value; 2nd child: location; 3rd child: 9 matrix elements.
            if (!nextStartElement()) throw Exception(QStringLiteral("Handle content expected."));
            handle->setParameterizedLocation(ParameterizedLocation(0, parseDouble(reader.attributes().value(QLatin1String("value")).toString())));
            reader.skipCurrentElement();
            if (!nextStartElement()) throw Exception(QStringLiteral("Handle content expected."));
            const double x = parseDouble(reader.attributes().value(QLatin1String("x")).toString());
            const double y = parseDouble(reader.attributes().value(QLatin1String("y")).toString());
            handle->setLocation(PointD(x, y));
            reader.skipCurrentElement();
            if (!nextStartElement()) throw Exception(QStringLiteral("Handle content expected."));
            GeneralMatrix matrix(3, 3);
            handle->setMarkerDrawer(handleDrawer);
            for (int i = 0; i < 3; i++) {
                for (int j = 0; j < 3; j++) {
                    if (!nextStartElement()) throw Exception(QStringLiteral("Matrix element expected."));
                    matrix.setElement(i, j, parseDouble(reader.attributes().value(QLatin1String("value")).toString()));
                    reader.skipCurrentElement();
                }
            }
            handle->setTransformationMatrix(matrix);
            reader.skipCurrentElement();  // rest of the matrix element
            reader.skipCurrentElement();  // rest of the Handle element
            handleCollection.add(handle);
        }
        if (!nextStartElement()) throw Exception(QStringLiteral("Map element expected."));
        const QString base64 = reader.readElementText();
        map = std::make_shared<Map>(io::loadImage(QByteArray::fromBase64(base64.toLatin1())).image);
        if (reader.hasError()) throw Exception(reader.errorString());
    } catch (const std::exception& e) {
        throw Exception(QString::fromStdString(e.what()));
    }
    auto route = std::make_shared<Route>(std::vector<RouteSegmentPtr>{routeSegment});
    auto document = std::make_shared<Document>(map, route, std::make_shared<LapCollection>(), GeneralMatrix(), settings);
    for (const auto& handle : handleCollection) (*document->sessions())[0]->addHandle(handle);
    document->setFileFormat(QuickRouteFileFormat::Xml);
    document->initialize();
    updateDocumentToCurrentVersion(*document);
    return document;
}

DocumentPtr Document::openFromJpeg(const QString& fileName, const DocumentSettingsPtr& settings) { return io::openJpeg(fileName, settings); }

}  // namespace fr
