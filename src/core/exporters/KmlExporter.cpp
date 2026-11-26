#include "core/exporters/KmlExporter.h"

#include "core/ColorRange.h"
#include "core/Document.h"
#include "core/DocumentProperties.h"
#include "core/LinearAlgebraUtil.h"
#include "core/Route.h"
#include "core/RouteLineSettings.h"
#include "core/RouteSegment.h"
#include "core/Session.h"
#include "core/SessionCollection.h"
#include "core/SessionInfo.h"
#include "core/SessionPerson.h"
#include "core/SessionSettings.h"
#include "core/Strings.h"
#include "core/exporters/ExportUtil.h"

#include <QBuffer>
#include <QPainter>
#include <QPainterPath>
#include <QXmlStreamWriter>

#ifdef FR_HAVE_MINIZ
#include <miniz.h>
#endif

namespace fr::exporters {

using detail::netDouble;

namespace {
const QSize iconSize(16, 16);
const QSize replayMarkerIconSize(10, 10);
QPen replayMarkerBorderPen() { return QPen(colorFromArgb(64, 0, 0, 0), 1.0); }

QByteArray pngBytes(const QImage& image) {
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return bytes;
}

QImage newBitmap(int w, int h) {
    QImage image(w, h, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    return image;
}

// Convert.ToInt32 (banker's rounding)
int toInt32(double v) { return static_cast<int>(std::nearbyint(v)); }

QString fileNameOf(const QString& path) {
    const int i = std::max(path.lastIndexOf('/'), path.lastIndexOf('\\'));
    return i >= 0 ? path.mid(i + 1) : path;
}
}  // namespace

// ---------------------------------------------------------------------------
KmlExporter::KmlExporter() = default;

KmlExporter::KmlExporter(const DocumentPtr& document, const ImageExporterPtr& imageExporter, QIODevice* outputStream) : KmlExporter() {
    kmlExportDocuments_.push_back(std::make_shared<KmlExportDocument>(document, imageExporter));
    outputStream_ = outputStream;
}

KmlExporter::KmlExporter(const DocumentPtr& document, const ImageExporterPtr& imageExporter, const SessionCollectionPtr& sessions,
                         QIODevice* outputStream)
    : KmlExporter() {
    kmlExportDocuments_.push_back(std::make_shared<KmlExportDocument>(document, sessions, imageExporter));
    outputStream_ = outputStream;
}

KmlExporter::KmlExporter(const QStringList& documentFileNames, const ImageExporterPropertiesPtr& imageExporterProperties, QIODevice* outputStream)
    : KmlExporter() {
    for (const QString& f : documentFileNames) kmlExportDocuments_.push_back(std::make_shared<KmlExportDocument>(f, imageExporterProperties));
    outputStream_ = outputStream;
}

// ---------------------------------------------------------------------------
void KmlExporter::addFileToKmz(const QString& pathInArchive, const QByteArray& data) {
    for (auto& e : kmzEntries_) {
        if (e.first == pathInArchive) {
            e.second = data;
            return;
        }
    }
    kmzEntries_.emplace_back(pathInArchive, data);
}

void KmlExporter::exportKmz(const QString&) {
#ifndef FR_HAVE_MINIZ
    throw Exception(QStringLiteral("KMZ export is not available (FastRoute was built without miniz)."));
#else
    if (!kmlProperties_) kmlProperties_ = std::make_shared<KmlProperties>();
    kmzEntries_.clear();
    overlayFiles_.clear();
    routeLineStyles_.clear();
    markerStyles_.clear();
    kmzEntries_.emplace_back(QStringLiteral("files/"), QByteArray());

    // overlays
    int num = 0;
    groundOverlays_.clear();
    for (const auto& doc : kmlExportDocuments_) {
        if (kmlProperties_->mapType() == KmlExportMapType::None) continue;
        const ImageExporterPtr& ie = doc->imageExporter();
        const QString href = "files/o" + QString::number(num) + "." + QString::fromLatin1(ie->properties()->encodingInfo()->mimeType()).replace("image/", "");
        QBuffer buffer;
        buffer.open(QIODevice::WriteOnly);
        ie->setOutputStream(&buffer);
        switch (kmlProperties_->mapType()) {
            case KmlExportMapType::Map: ie->properties()->setRouteDrawingMode(Document::RouteDrawingMode::None); break;
            case KmlExportMapType::MapAndRoute: ie->properties()->setRouteDrawingMode(Document::RouteDrawingMode::Extended); break;
            default: break;
        }
        ie->exportImage();
        ie->setOutputStream(nullptr);
        overlayFiles_[href] = buffer.data();
        groundOverlays_[doc.get()] = std::make_shared<KmlGroundOverlay>(href, KmlGroundOverlay::GroundOverlayType::File);
        num++;
    }

    // doc.kml
    QByteArray kml;
    {
        QBuffer buffer(&kml);
        buffer.open(QIODevice::WriteOnly);
        QXmlStreamWriter writer(&buffer);
        writer.setAutoFormatting(true);
        writer.setAutoFormattingIndent(2);
        createKml(writer);
    }
    addFileToKmz(QStringLiteral("doc.kml"), kml);

    // zip
    mz_zip_archive zip{};
    if (!mz_zip_writer_init_heap(&zip, 0, 0)) throw Exception(QStringLiteral("Could not create the KMZ file."));
    bool ok = true;
    for (const auto& [name, data] : kmzEntries_) {
        const QByteArray n = name.toUtf8();
        ok = ok && mz_zip_writer_add_mem(&zip, n.constData(), data.constData(), static_cast<size_t>(data.size()), MZ_DEFAULT_COMPRESSION);
    }
    void* buf = nullptr;
    size_t size = 0;
    ok = ok && mz_zip_writer_finalize_heap_archive(&zip, &buf, &size);
    QByteArray zipped;
    if (ok) zipped = QByteArray(static_cast<const char*>(buf), static_cast<qsizetype>(size));
    mz_zip_writer_end(&zip);
    if (!ok) throw Exception(QStringLiteral("Could not create the KMZ file."));
    if (!outputStream_ || outputStream_->write(zipped) != zipped.size()) throw Exception(QStringLiteral("Could not write the KMZ file."));
#endif
}

// ---------------------------------------------------------------------------
void KmlExporter::createKml(QXmlStreamWriter& writer) {
    const bool singleDocument = kmlExportDocuments_.size() == 1;
    writer.writeStartDocument();
    writer.writeStartElement(QStringLiteral("kml"));
    if (!singleDocument) {
        createDocumentElement(Strings::QuickRouteKmlData(), true, writer);
        createStyles(writer);
    }
    int num = 0;
    int sessionCount = 0;
    for (const auto& doc : kmlExportDocuments_) {
        if (singleDocument) {
            createDocumentElement(doc->document()->properties()->name(), false, writer);
            createStyles(writer);
        } else {
            createFolderElement(doc->document()->properties()->name(), false, writer);
        }
        if (kmlProperties_->mapType() != KmlExportMapType::None) createGroundOverlay(*doc, num, writer);
        const bool singleSession = doc->sessions()->count() == 1;
        for (const SessionPtr& session : *doc->sessions()) {
            if (!singleSession) {
                // (the original computes an "Untitled n" fallback name but does not use it)
                createFolderElement(session->sessionInfo()->person() ? session->sessionInfo()->person()->toString() : QString(), false, writer);
                writer.writeTextElement(QStringLiteral("styleUrl"), "#si" + QString::number(sessionCount));
            }
            createRouteLines(session, *doc, sessionCount, writer);
            createReplay(session, *doc, sessionCount, writer);
            if (!singleSession) writer.writeEndElement();
            sessionCount++;
        }
        writer.writeEndElement();
        num++;
    }
    if (!singleDocument) writer.writeEndElement();
    writer.writeEndElement();
    writer.writeEndDocument();
}

void KmlExporter::createFolderElement(const QString& name, bool openChildren, QXmlStreamWriter& writer) {
    writer.writeStartElement(QStringLiteral("Folder"));
    writer.writeTextElement(QStringLiteral("name"), name);
    writer.writeTextElement(QStringLiteral("open"), openChildren ? "1" : "0");
}

void KmlExporter::createDocumentElement(const QString& name, bool openChildren, QXmlStreamWriter& writer) {
    writer.writeStartElement(QStringLiteral("Document"));
    writer.writeTextElement(QStringLiteral("name"), name);
    writer.writeTextElement(QStringLiteral("open"), openChildren ? "1" : "0");
    writer.writeTextElement(QStringLiteral("styleUrl"), QStringLiteral("#quickRouteIcon"));
}

void KmlExporter::createStyles(QXmlStreamWriter& writer) {
    createGeneralStyles(writer);
    createIconStyles(writer);
    createRouteLineStyles(writer);
    createReplayStyles(writer);
}

void KmlExporter::createGeneralStyles(QXmlStreamWriter& writer) {
    if (kmlProperties_->routeType() != KmlExportRouteType::None || kmlProperties_->replayType() != KmlExportReplayType::None) {
        writer.writeStartElement(QStringLiteral("Style"));
        writer.writeAttribute(QStringLiteral("id"), QStringLiteral("hideChildren"));
        writer.writeStartElement(QStringLiteral("ListStyle"));
        writer.writeTextElement(QStringLiteral("listItemType"), QStringLiteral("checkHideChildren"));
        writer.writeEndElement();
        writer.writeEndElement();
    }
}

void KmlExporter::createIconStyles(QXmlStreamWriter& writer) {
    iconStyleCount_ = 0;
    QImage headerLogo(QStringLiteral(":/icons/HeaderLogo.png"));
    if (headerLogo.isNull()) headerLogo = newBitmap(16, 16);  // FastRoute: resources not linked
    createIconStyle(headerLogo, QStringLiteral("quickRouteIcon"), true, writer);
    int num = 0;
    int num2 = 0;
    for (const auto& doc : kmlExportDocuments_) {
        if (kmlProperties_->mapType() != KmlExportMapType::None) {
            const QImage original = QImage::fromData(overlayFiles_[groundOverlays_[doc.get()]->href()]);
            createIconStyle(createMapThumbnail(original, iconSize), "oi" + QString::number(num), true, writer);
            num++;
        }
        for (const SessionPtr& session : *doc->sessions()) {
            const KmlLineStylePtr routeLineStyle = getRouteLineStyleForSession(session);
            const KmlMarkerStylePtr replayMarkerStyle = getReplayMarkerStyleForSession(session);
            if (doc->sessions()->count() > 1) {
                createIconStyle(createReplayMarkerThumbnail(routeLineStyle->color(), replayMarkerIconSize, iconSize), "si" + QString::number(num2), true,
                                writer);
            }
            if (kmlProperties_->routeType() != KmlExportRouteType::None) {
                createIconStyle(createRouteThumbnail(*session->route(), iconSize, routeLineStyle->color(), 0.5), "ri" + QString::number(num2), false,
                                writer);
            }
            if (kmlProperties_->replayType() != KmlExportReplayType::None) {
                createIconStyle(createReplayThumbnail(routeLineStyle->color(), iconSize), "rfi" + QString::number(num2),
                                kmlProperties_->hasReplayTails(), writer);
                if (kmlProperties_->hasReplayTails()) {
                    createIconStyle(createReplayMarkerThumbnail(replayMarkerStyle->color(), replayMarkerIconSize, iconSize),
                                    "rmi" + QString::number(num2), false, writer);
                    createIconStyle(createReplayTailThumbnail(iconSize, replayMarkerStyle->color(), 2.0), "rti" + QString::number(num2), false, writer);
                }
            }
            num2++;
        }
    }
}

void KmlExporter::createRouteLineStyles(QXmlStreamWriter& writer) {
    const auto& p = *kmlProperties_;
    if (p.routeType() == KmlExportRouteType::Monochrome || (p.hasReplayTails() && p.replayType() == KmlExportReplayType::Monochrome))
        createMonochromeRouteLineStyles();
    if (p.routeType() == KmlExportRouteType::ColorCoded || (p.hasReplayTails() && p.replayType() == KmlExportReplayType::ColorCoded))
        createColorCodedRouteLineStyles();
    for (const auto& [style, id] : routeLineStyles_) {
        writer.writeStartElement(QStringLiteral("Style"));
        writer.writeAttribute(QStringLiteral("id"), id);
        writer.writeStartElement(QStringLiteral("LineStyle"));
        writer.writeTextElement(QStringLiteral("color"), style.getColorAsString());
        writer.writeTextElement(QStringLiteral("width"), netDouble(style.width()));
        writer.writeEndElement();
        writer.writeEndElement();
    }
}

void KmlExporter::createMonochromeRouteLineStyles() {
    for (const auto& doc : kmlExportDocuments_)
        for (const SessionPtr& session : *doc->sessions()) getLineStyleId(getRouteLineStyleForSession(session));
}

void KmlExporter::createColorCodedRouteLineStyles() {
    for (const auto& doc : kmlExportDocuments_) {
        for (const SessionPtr& session : *doc->sessions()) {
            const SessionSettingsPtr ss = doc->imageExporter()->properties()->sessionSettings() ? doc->imageExporter()->properties()->sessionSettings()
                                                                                                 : session->settings();
            for (const auto& segment : getRouteForSession(session, doc.get())->segments())
                for (const auto& wp : segment->waypoints()) getLineStyleId(getLineStyleFromWaypoint(*wp, *doc->imageExporter(), *ss));
        }
    }
}

void KmlExporter::createReplayStyles(QXmlStreamWriter& writer) {
    switch (kmlProperties_->replayType()) {
        case KmlExportReplayType::Monochrome: createMonochromeReplayStyles(); break;
        case KmlExportReplayType::ColorCoded: createColorCodedReplayStyles(); break;
        default: break;
    }
    for (const auto& [style, id] : markerStyles_) {
        writer.writeStartElement(QStringLiteral("Style"));
        writer.writeAttribute(QStringLiteral("id"), id);
        writer.writeStartElement(QStringLiteral("IconStyle"));
        writer.writeStartElement(QStringLiteral("Icon"));
        const QString value = "files/" + id + ".png";
        const int size = toInt32(style.size());
        QImage bitmap = newBitmap(std::max(1, size), std::max(1, size));
        {
            QPainter g(&bitmap);
            g.setRenderHint(QPainter::Antialiasing, true);
            const QRectF r(0, 0, static_cast<float>(style.size() - 1.0), static_cast<float>(style.size() - 1.0));
            g.setPen(Qt::NoPen);
            g.setBrush(style.color());
            g.drawEllipse(r);
            g.setPen(replayMarkerBorderPen());
            g.setBrush(Qt::NoBrush);
            g.drawEllipse(r);
        }
        addFileToKmz(value, pngBytes(bitmap));
        writer.writeTextElement(QStringLiteral("href"), value);
        writer.writeEndElement();
        writer.writeTextElement(QStringLiteral("scale"), QStringLiteral("0.3"));
        writer.writeEndElement();
        writer.writeEndElement();
    }
}

void KmlExporter::createMonochromeReplayStyles() {
    for (const auto& doc : kmlExportDocuments_)
        for (const SessionPtr& session : *doc->sessions()) getMarkerStyleId(getReplayMarkerStyleForSession(session));
}

void KmlExporter::createColorCodedReplayStyles() {
    for (const auto& doc : kmlExportDocuments_) {
        for (const SessionPtr& session : *doc->sessions()) {
            const SessionSettingsPtr ss = doc->imageExporter()->properties()->sessionSettings() ? doc->imageExporter()->properties()->sessionSettings()
                                                                                                 : session->settings();
            for (const auto& segment : getRouteForSession(session, doc.get())->segments())
                for (const auto& wp : segment->waypoints()) getMarkerStyleId(getMarkerStyleFromWaypoint(*wp, *doc->imageExporter(), *ss));
        }
    }
}

KmlLineStylePtr KmlExporter::getLineStyleFromWaypoint(const Waypoint& waypoint, const ImageExporter& imageExporter, const SessionSettings& ss) const {
    const WaypointAttribute a = imageExporter.properties()->colorCodingAttribute();
    const RouteLineSettings& rls = *ss.routeLineSettingsCollection().at(a);
    auto style = std::make_shared<KmlLineStyle>();
    const auto it = waypoint.attributes().find(a);
    const double value = it != waypoint.attributes().end() ? it->second.value_or(0.0) : 0.0;
    style->setColor(rls.colorRange()->getColor(value, noOfColorCodedSteps_));
    style->setWidth((rls.maskVisible() ? 2.0 * rls.maskWidth() : 0.0) + rls.width());
    return style;
}

KmlMarkerStylePtr KmlExporter::getMarkerStyleFromWaypoint(const Waypoint& waypoint, const ImageExporter& imageExporter, const SessionSettings& ss) const {
    const WaypointAttribute a = imageExporter.properties()->colorCodingAttribute();
    const RouteLineSettings& rls = *ss.routeLineSettingsCollection().at(a);
    auto style = std::make_shared<KmlMarkerStyle>();
    const auto it = waypoint.attributes().find(a);
    const double value = it != waypoint.attributes().end() ? it->second.value_or(0.0) : 0.0;
    style->setColor(rls.colorRange()->getColor(value, noOfColorCodedSteps_));
    style->setSize(replayMarkerSizeFactor * ((rls.maskVisible() ? 2.0 * rls.maskWidth() : 0.0) + rls.width()));
    return style;
}

KmlLineStylePtr KmlExporter::getRouteLineStyleForSession(const SessionPtr& s) const {
    const auto it = routeLineStyleForSessions_.find(s.get());
    return it != routeLineStyleForSessions_.end() ? it->second : kmlProperties_->routeLineStyle();
}

KmlMarkerStylePtr KmlExporter::getReplayMarkerStyleForSession(const SessionPtr& s) const {
    const auto it = replayMarkerStyleForSessions_.find(s.get());
    return it != replayMarkerStyleForSessions_.end() ? it->second : kmlProperties_->replayMarkerStyle();
}

QString KmlExporter::getLineStyleId(const KmlLineStylePtr& style) {
    for (const auto& [s, id] : routeLineStyles_)
        if (s.equals(*style)) return id;
    const QString id = "l" + QString::number(routeLineStyles_.size());
    routeLineStyles_.emplace_back(*style, id);
    return id;
}

QString KmlExporter::getMarkerStyleId(const KmlMarkerStylePtr& style) {
    for (const auto& [s, id] : markerStyles_)
        if (s.equals(*style)) return id;
    const QString id = "m" + QString::number(markerStyles_.size());
    markerStyles_.emplace_back(*style, id);
    return id;
}

RoutePtr KmlExporter::getRouteForSession(const SessionPtr& session, KmlExportDocument* parentDocument) {
    if (kmlProperties_->routeAdaptionStyle() != KmlRouteAdaptationStyle::NoAdaption && kmlProperties_->mapType() != KmlExportMapType::None) {
        auto it = adaptedRoutes_.find(session.get());
        if (it == adaptedRoutes_.end()) {
            const SessionPtr baseSession = (!parentDocument || parentDocument->sessions()->count() == 0 ||
                                            kmlProperties_->routeAdaptionStyle() == KmlRouteAdaptationStyle::AdaptToSessionMapImage)
                                               ? session
                                               : (*parentDocument->sessions())[0];
            it = adaptedRoutes_.emplace(session.get(), session->createRouteAdaptedToSingleTransformationMatrix(*baseSession)).first;
        }
        return it->second;
    }
    return session->route();
}

void KmlExporter::createGroundOverlay(KmlExportDocument& doc, int documentCount, QXmlStreamWriter& writer) {
    const auto it = groundOverlays_.find(&doc);
    if (it == groundOverlays_.end() || !it->second) return;
    writer.writeStartElement(QStringLiteral("GroundOverlay"));
    writer.writeTextElement(QStringLiteral("name"), Strings::Map());
    writer.writeTextElement(QStringLiteral("styleUrl"), "#oi" + QString::number(documentCount));
    writer.writeStartElement(QStringLiteral("Icon"));
    writer.writeTextElement(QStringLiteral("href"), getGroundOverlayUrl(doc));
    writer.writeEndElement();
    const auto corners = getOrthogonallyRotatedCorners(doc);
    if (corners) {
        const auto& c = *corners;
        writer.writeStartElement(QStringLiteral("LatLonBox"));
        writer.writeTextElement(QStringLiteral("north"), netDouble(std::max(c[1].latitude(), c[2].latitude())));
        writer.writeTextElement(QStringLiteral("south"), netDouble(std::min(c[0].latitude(), c[3].latitude())));
        writer.writeTextElement(QStringLiteral("east"), netDouble(std::max(c[2].longitude(), c[3].longitude())));
        writer.writeTextElement(QStringLiteral("west"), netDouble(std::min(c[0].longitude(), c[1].longitude())));
        writer.writeTextElement(QStringLiteral("rotation"), netDouble(getImageRotationD(doc)));
        writer.writeEndElement();
    }
    writer.writeEndElement();
}

QString KmlExporter::getGroundOverlayUrl(KmlExportDocument& doc) {
    const auto it = groundOverlays_.find(&doc);
    if (it != groundOverlays_.end()) {
        const KmlGroundOverlay& o = *it->second;
        switch (o.type()) {
            case KmlGroundOverlay::GroundOverlayType::Url: return o.href();
            case KmlGroundOverlay::GroundOverlayType::File: {
                const QString fileName = fileNameOf(o.href());
                addFileToKmz(fileName, overlayFiles_[o.href()]);  // added at the archive root, like the original
                return fileName;
            }
        }
    }
    return QString();
}

void KmlExporter::createRouteLines(const SessionPtr& session, KmlExportDocument& parentDocument, int sessionCount, QXmlStreamWriter& writer) {
    if (kmlProperties_->routeType() == KmlExportRouteType::None) return;
    createFolderElement(Strings::Route(), false, writer);
    writer.writeTextElement(QStringLiteral("styleUrl"), "#ri" + QString::number(sessionCount));
    switch (kmlProperties_->routeType()) {
        case KmlExportRouteType::Monochrome: createMonochromeRouteLines(session, parentDocument, writer); break;
        case KmlExportRouteType::ColorCoded: createColorCodedRouteLines(session, parentDocument, writer); break;
        default: break;
    }
    writer.writeEndElement();
}

void KmlExporter::createMonochromeRouteLines(const SessionPtr& session, KmlExportDocument& parentDocument, QXmlStreamWriter& writer) {
    for (const auto& segment : getRouteForSession(session, &parentDocument)->segments())
        createLineStringPlacemark(segment->waypoints(), getRouteLineStyleForSession(session), std::nullopt, std::nullopt, writer);
}

void KmlExporter::createColorCodedRouteLines(const SessionPtr& session, KmlExportDocument& parentDocument, QXmlStreamWriter& writer) {
    const ImageExporter& ie = *parentDocument.imageExporter();
    const SessionSettingsPtr ss = ie.properties()->sessionSettings() ? ie.properties()->sessionSettings() : session->settings();
    for (const auto& segment : getRouteForSession(session, &parentDocument)->segments()) {
        std::vector<WaypointPtr> list;
        WaypointPtr previous;
        KmlLineStylePtr style;
        for (const auto& wp : segment->waypoints()) {
            if (!previous) {
                previous = wp;
                list.push_back(wp);
                continue;
            }
            style = getLineStyleFromWaypoint(*previous, ie, *ss);
            const KmlLineStylePtr style2 = getLineStyleFromWaypoint(*wp, ie, *ss);
            list.push_back(wp);
            if (!style2->equals(*style)) {
                createLineStringPlacemark(list, style, std::nullopt, std::nullopt, writer);
                list = {wp};
            }
            previous = wp;
        }
        // FastRoute: a single-waypoint segment has no style in the original (null style -> crash); use the first waypoint's.
        if (!style && previous) style = getLineStyleFromWaypoint(*previous, ie, *ss);
        if (style) createLineStringPlacemark(list, style, std::nullopt, std::nullopt, writer);
    }
}

void KmlExporter::createLineStringPlacemark(const std::vector<WaypointPtr>& waypoints, const KmlLineStylePtr& routeLineStyle,
                                            const std::optional<DateTime>& appearTime, const std::optional<DateTime>& disappearTime,
                                            QXmlStreamWriter& writer) {
    writer.writeStartElement(QStringLiteral("Placemark"));
    writer.writeTextElement(QStringLiteral("styleUrl"), "#" + getLineStyleId(routeLineStyle));
    if (appearTime || disappearTime) {
        writer.writeStartElement(QStringLiteral("TimeSpan"));
        if (appearTime) writer.writeTextElement(QStringLiteral("begin"), formatTime(appearTime->toUniversalTime()));
        if (disappearTime) writer.writeTextElement(QStringLiteral("end"), formatTime(disappearTime->toUniversalTime()));
        writer.writeEndElement();
    }
    writer.writeStartElement(QStringLiteral("LineString"));
    writer.writeTextElement(QStringLiteral("extrude"), QStringLiteral("1"));
    writer.writeTextElement(QStringLiteral("tessellate"), QStringLiteral("1"));
    writer.writeStartElement(QStringLiteral("coordinates"));
    QString coordinates;
    for (const auto& wp : waypoints) coordinates += netDouble(wp->longLat().longitude()) + "," + netDouble(wp->longLat().latitude()) + " ";
    writer.writeCharacters(coordinates);
    writer.writeEndElement();
    writer.writeEndElement();
    writer.writeEndElement();
}

void KmlExporter::createReplay(const SessionPtr& session, KmlExportDocument& parentDocument, int sessionCount, QXmlStreamWriter& writer) {
    if (kmlProperties_->replayType() == KmlExportReplayType::None) return;
    createFolderElement(Strings::Replay(), false, writer);
    writer.writeTextElement(QStringLiteral("styleUrl"), "#rfi" + QString::number(sessionCount));
    if (kmlProperties_->hasReplayTails()) {
        createFolderElement(Strings::ReplayPosition(), false, writer);
        writer.writeTextElement(QStringLiteral("styleUrl"), "#rmi" + QString::number(sessionCount));
    }
    createReplayMarkers(session, parentDocument, writer);
    if (kmlProperties_->hasReplayTails()) writer.writeEndElement();
    for (const auto& tail : kmlProperties_->replayTails()) {
        createFolderElement(Strings::ReplayTail(), false, writer);
        writer.writeTextElement(QStringLiteral("styleUrl"), "#rti" + QString::number(sessionCount));
        createReplayTails(session, parentDocument, *tail, writer);
        writer.writeEndElement();
    }
    writer.writeEndElement();
}

void KmlExporter::createReplayMarkers(const SessionPtr& session, KmlExportDocument& parentDocument, QXmlStreamWriter& writer) {
    const ImageExporter& ie = *parentDocument.imageExporter();
    const SessionSettingsPtr ss = ie.properties()->sessionSettings() ? ie.properties()->sessionSettings() : session->settings();
    KmlMarkerStylePtr style;
    if (kmlProperties_->replayType() == KmlExportReplayType::Monochrome) style = getReplayMarkerStyleForSession(session);
    const RoutePtr route = getRouteForSession(session, &parentDocument);
    const TimeSpan interval = kmlProperties_->replayTimeInterval();
    for (const auto& segment : route->segments()) {
        const DateTime last = segment->lastWaypoint()->time();
        for (const auto& item : route->getEquallySpacedWaypoints(segment->firstWaypoint()->time(), last, interval)) {
            std::optional<DateTime> disappearTime = last;
            if (item->time().add(interval) <= last) disappearTime = item->time().add(interval).subtract(TimeSpan(10000));
            if (kmlProperties_->replayType() == KmlExportReplayType::ColorCoded) style = getMarkerStyleFromWaypoint(*item, ie, *ss);
            createReplayPlacemark(*item, style, item->time(), disappearTime, writer);
        }
    }
}

void KmlExporter::createReplayTails(const SessionPtr& session, KmlExportDocument& parentDocument, const KmlReplayTail& templateTail,
                                    QXmlStreamWriter& writer) {
    const ImageExporter& ie = *parentDocument.imageExporter();
    const SessionSettingsPtr ss = ie.properties()->sessionSettings() ? ie.properties()->sessionSettings() : session->settings();
    KmlLineStylePtr routeLineStyle;
    if (kmlProperties_->replayType() == KmlExportReplayType::Monochrome)
        routeLineStyle = templateTail.routeLineStyle() ? templateTail.routeLineStyle() : getRouteLineStyleForSession(session);
    const RoutePtr route = getRouteForSession(session, &parentDocument);
    for (const auto& segment : route->segments()) {
        const DateTime first = segment->firstWaypoint()->time();
        const DateTime last = segment->lastWaypoint()->time();
        const auto waypoints = route->getEquallySpacedWaypoints(first, last, kmlProperties_->replayTimeInterval());
        for (size_t i = 1; i < waypoints.size(); i++) {
            const WaypointPtr& w0 = waypoints[i - 1];
            const WaypointPtr& w1 = waypoints[i];
            std::optional<DateTime> t0, t1;
            if (templateTail.startVisible()) {
                const TimeSpan sv = *templateTail.startVisible();
                t0 = w1->time().add(sv);
                if (*t0 < first.add(sv)) t0 = first;
                if (*t0 > last.add(sv)) t0 = last;
            }
            if (templateTail.endVisible()) {
                const TimeSpan ev = *templateTail.endVisible();
                t1 = w1->time().add(ev).subtract(TimeSpan(10000));
                if (*t1 < first.add(ev)) t1 = first;
                if (*t1 > last.add(ev)) t1 = last;
            }
            if (kmlProperties_->replayType() == KmlExportReplayType::ColorCoded) routeLineStyle = getLineStyleFromWaypoint(*w1, ie, *ss);
            createLineStringPlacemark({w0, w1}, routeLineStyle, t0, t1, writer);
        }
    }
}

void KmlExporter::createReplayPlacemark(const Waypoint& waypoint, const KmlMarkerStylePtr& style, const std::optional<DateTime>& appearTime,
                                        const std::optional<DateTime>& disappearTime, QXmlStreamWriter& writer) {
    writer.writeStartElement(QStringLiteral("Placemark"));
    writer.writeTextElement(QStringLiteral("styleUrl"), "#" + getMarkerStyleId(style));
    if (appearTime || disappearTime) {
        writer.writeStartElement(QStringLiteral("TimeSpan"));
        if (appearTime) writer.writeTextElement(QStringLiteral("begin"), formatTime(appearTime->toUniversalTime()));
        if (disappearTime) writer.writeTextElement(QStringLiteral("end"), formatTime(disappearTime->toUniversalTime()));
        writer.writeEndElement();
    } else {
        writer.writeStartElement(QStringLiteral("TimeStamp"));
        writer.writeTextElement(QStringLiteral("when"), formatTime(waypoint.time().toUniversalTime()));
        writer.writeEndElement();
    }
    writer.writeStartElement(QStringLiteral("Point"));
    writer.writeTextElement(QStringLiteral("coordinates"), netDouble(waypoint.longLat().longitude()) + "," + netDouble(waypoint.longLat().latitude()));
    writer.writeEndElement();
    writer.writeEndElement();
}

void KmlExporter::createIconStyle(const QImage& bitmap, const QString& styleId, bool showChildren, QXmlStreamWriter& writer) {
    writer.writeStartElement(QStringLiteral("Style"));
    writer.writeAttribute(QStringLiteral("id"), styleId);
    writer.writeStartElement(QStringLiteral("ListStyle"));
    if (!showChildren) writer.writeTextElement(QStringLiteral("listItemType"), QStringLiteral("checkHideChildren"));
    writer.writeStartElement(QStringLiteral("ItemIcon"));
    writer.writeTextElement(QStringLiteral("state"), QStringLiteral("open closed"));
    writer.writeTextElement(QStringLiteral("href"), "files/i" + QString::number(iconStyleCount_) + ".png");
    saveBitmapToKmz(bitmap, QStringLiteral("files"), "i" + QString::number(iconStyleCount_) + ".png");
    writer.writeEndElement();
    writer.writeEndElement();
    writer.writeEndElement();
    iconStyleCount_++;
}

void KmlExporter::saveBitmapToKmz(const QImage& bitmap, const QString& path, const QString& fileName) {
    addFileToKmz(path + "/" + fileName, pngBytes(bitmap));
}

// ---------------------------------------------------------------------------
// thumbnails
QImage KmlExporter::createMapThumbnail(const QImage& original, const QSize& thumbnailSize) {
    QImage bitmap = newBitmap(thumbnailSize.width(), thumbnailSize.height());
    if (original.isNull()) return bitmap;
    QPainter g(&bitmap);
    g.setRenderHint(QPainter::Antialiasing, true);
    g.setRenderHint(QPainter::SmoothPixmapTransform, true);
    const double num = std::min(static_cast<double>(thumbnailSize.width()) / original.width(), static_cast<double>(thumbnailSize.height()) / original.height());
    const QSize size(toInt32(num * original.width()), toInt32(num * original.height()));
    const QRect rect((thumbnailSize.width() - size.width()) / 2, (thumbnailSize.height() - size.height()) / 2, size.width() - 1, size.height() - 1);
    g.drawImage(QRectF(rect), original, QRectF(0, 0, original.width() - 1, original.height() - 1));
    g.setPen(QPen(colorFromArgb(92, 0, 0, 0), 1.0));
    g.setBrush(Qt::NoBrush);
    g.drawRect(rect);
    return bitmap;
}

QImage KmlExporter::createRouteThumbnail(const Route& route, const QSize& thumbnailSize, const QColor& routeLineColor, double routeLineWidth) {
    QImage bitmap = newBitmap(thumbnailSize.width(), thumbnailSize.width());
    const LongLat projectionOrigin = route.centerLongLat();
    double minX = 0, maxX = 0, minY = 0, maxY = 0;
    std::vector<std::vector<PointD>> list;
    for (const auto& segment : route.segments()) {
        std::vector<PointD> list2;
        for (const auto& wp : segment->waypoints()) {
            const PointD p = wp->longLat().project(projectionOrigin);
            list2.push_back(p);
            // (quirk: the original's "first point" test never matches after the Add, so the box starts at (0,0))
            minX = std::min(minX, p.x);
            minY = std::min(minY, p.y);
            maxX = std::max(maxX, p.x);
            maxY = std::max(maxY, p.y);
        }
        list.push_back(list2);
    }
    const double scale = std::min((thumbnailSize.width() - 1) / (maxX == minX ? 0.0 : maxX - minX), (thumbnailSize.height() - 1) / (maxY == minY ? 0.0 : maxY - minY));
    const double offsetX = (thumbnailSize.width() - (maxX - minX) * scale) / 2.0;
    const double offsetY = (thumbnailSize.height() - (maxY - minY) * scale) / 2.0;
    QPainter g(&bitmap);
    g.setRenderHint(QPainter::Antialiasing, true);
    g.setPen(QPen(routeLineColor, routeLineWidth));
    for (const auto& item : list) {
        if (item.size() <= 1) continue;
        QPolygonF poly;
        for (const auto& p : item)
            poly << QPointF(static_cast<float>(offsetX + scale * (p.x - minX)),
                            static_cast<float>(thumbnailSize.height() - 1 - (offsetY + scale * (p.y - minY))));
        g.drawPolyline(poly);
    }
    return bitmap;
}

QImage KmlExporter::createReplayThumbnail(const QColor& color, const QSize& thumbnailSize) {
    QImage bitmap = newBitmap(thumbnailSize.width(), thumbnailSize.width());
    QPainter g(&bitmap);
    g.setRenderHint(QPainter::Antialiasing, true);
    const QRectF rect(0.0, 3.1, 11.0, 11.0);
    const QPolygonF points{{3.5, 4.9}, {5.5, 4.9}, {5.5, 8.3}, {8.0, 10.4}, {7.1, 11.6}, {4.0, 9.0}};
    const QPolygonF points2{{11.0, 0.0}, {11.0, 7.5}, {15.0, 3.5}};
    g.setPen(Qt::NoPen);
    g.setBrush(color);
    g.drawEllipse(rect);
    g.setPen(replayMarkerBorderPen());
    g.setBrush(Qt::NoBrush);
    g.drawEllipse(rect);
    g.setPen(Qt::NoPen);
    g.setBrush(Qt::white);
    g.drawPolygon(points);
    g.setBrush(color);
    g.drawPolygon(points2);
    g.setPen(replayMarkerBorderPen());
    g.setBrush(Qt::NoBrush);
    g.drawPolygon(points2);
    return bitmap;
}

QImage KmlExporter::createReplayMarkerThumbnail(const QColor& color, const QSize& markerSize, const QSize& thumbnailSize) {
    QImage bitmap = newBitmap(thumbnailSize.width(), thumbnailSize.width());
    QPainter g(&bitmap);
    g.setRenderHint(QPainter::Antialiasing, true);
    const QRectF rect((thumbnailSize.width() - markerSize.width()) / 2, (thumbnailSize.height() - markerSize.height()) / 2, markerSize.width(),
                      markerSize.height());
    g.setPen(Qt::NoPen);
    g.setBrush(color);
    g.drawEllipse(rect);
    g.setPen(replayMarkerBorderPen());
    g.setBrush(Qt::NoBrush);
    g.drawEllipse(rect);
    return bitmap;
}

QImage KmlExporter::createReplayTailThumbnail(const QSize& thumbnailSize, const QColor& lineColor, double lineWidth) {
    QImage bitmap = newBitmap(thumbnailSize.width(), thumbnailSize.width());
    const QPolygonF points{{1.3, 10.7}, {1.7, 9.8}, {2.4, 9.0}, {3.1, 8.4}, {3.8, 7.9}, {4.7, 7.7}, {5.6, 7.4}, {6.4, 7.4},
                           {7.2, 7.4},  {8.1, 7.4}, {9.0, 7.3}, {9.7, 7.1}, {10.4, 6.7}, {11.1, 6.3}, {11.7, 5.6}};
    QPainter g(&bitmap);
    g.setRenderHint(QPainter::Antialiasing, true);
    g.setPen(QPen(lineColor, lineWidth));
    g.drawPolyline(points);
    const QRectF rect(10.0, 1.4, 5.0, 5.0);
    g.setPen(Qt::NoPen);
    g.setBrush(lineColor);
    g.drawEllipse(rect);
    g.setPen(replayMarkerBorderPen());
    g.setBrush(Qt::NoBrush);
    g.drawEllipse(rect);
    return bitmap;
}

// ---------------------------------------------------------------------------
namespace {
LongLat projectionOriginOf(const Document& document) {
    if (document.projectionOrigin()) return *document.projectionOrigin();
    // FastRoute: the original dereferences the (possibly null) document projection origin.
    return document.sessions()->count() > 0 ? (*document.sessions())[0]->projectionOrigin() : LongLat();
}
}  // namespace

std::optional<std::vector<LongLat>> KmlExporter::getOrthogonallyRotatedCorners(KmlExportDocument& doc) {
    const Document& document = *doc.document();
    const ImageExporter& ie = *doc.imageExporter();
    const auto corners = document.getImageCornersLongLat(ie.imageBounds(), ie.mapBounds(), ie.properties()->percentualSize());
    const double angle = LinearAlgebraUtil::toRadians(getImageRotationD(doc));
    if (corners.size() < 4) return std::nullopt;
    const LongLat po = projectionOriginOf(document);
    const LongLat center = corners[0] / 4.0 + corners[1] / 4.0 + corners[2] / 4.0 + corners[3] / 4.0;
    const PointD rotationCenter = center.project(po);
    std::vector<LongLat> result;
    for (int i = 0; i < 4; i++) result.push_back(LongLat::deproject(LinearAlgebraUtil::rotate(corners[i].project(po), rotationCenter, angle), po));
    return result;
}

double KmlExporter::getImageRotationD(KmlExportDocument& doc) {
    const Document& document = *doc.document();
    const ImageExporter& ie = *doc.imageExporter();
    const auto corners = document.getImageCornersLongLat(ie.imageBounds(), ie.mapBounds(), ie.properties()->percentualSize());
    const LongLat po = projectionOriginOf(document);
    const PointD p0 = corners[0].project(po);
    const PointD p3 = corners[3].project(po);
    return LinearAlgebraUtil::getAngleD(p3 - p0);
}

QString KmlExporter::formatTime(const DateTime& time) { return detail::isoTimeWithTrimmedFraction(time); }

}  // namespace fr::exporters
