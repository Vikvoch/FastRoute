// .qrt (BinaryFormatter) and QuickRoute JPEG document I/O. See docs/qrt-format.md for the format.
#include "io/DocumentIO.h"

#include "core/CircleDrawer.h"
#include "core/ColorRange.h"
#include "core/ColorRangeIntervalSliderSettings.h"
#include "core/DiscAndCircleDrawer.h"
#include "core/DiscDrawer.h"
#include "core/Document.h"
#include "core/DocumentProperties.h"
#include "core/DocumentSettings.h"
#include "core/Foundation.h"
#include "core/GeneralMatrix.h"
#include "core/Gradient.h"
#include "core/GradientColorEntry.h"
#include "core/Handle.h"
#include "core/Lap.h"
#include "core/LapCollection.h"
#include "core/LapHistogramSettings.h"
#include "core/Map.h"
#include "core/MarkerType.h"
#include "core/QuickRouteFileFormat.h"
#include "core/Route.h"
#include "core/RouteLineSettings.h"
#include "core/RouteSegment.h"
#include "core/Session.h"
#include "core/SessionCollection.h"
#include "core/SessionInfo.h"
#include "core/SessionPerson.h"
#include "core/SessionSettings.h"
#include "core/Waypoint.h"
#include "io/Exif.h"
#include "io/JpegSegments.h"
#include "io/ImageLoader.h"
#include "io/QuickRouteJpegExtensionData.h"
#include "io/nrbf/Nrbf.h"
#include "io/nrbf/NrbfReader.h"
#include "io/nrbf/NrbfWriter.h"

#include <QBuffer>
#include <QFile>
#include <QImageWriter>
#include <QPainter>
#include <QSaveFile>

#include <cstring>
#include <unordered_map>

namespace fr::io {

using namespace nrbf;

namespace {

const QString QrNs = QStringLiteral("QuickRoute.BusinessEntities.");
const QString QrLib = QStringLiteral("QuickRoute.BusinessEntities, Version=2.4.0.0, Culture=neutral, PublicKeyToken=null");

QString aqn(const QString& shortName) { return assemblyQualifiedName(QrNs + shortName, QrLib); }
TypeInfo qrType(const QString& shortName) { return TypeInfo::userClass(QrNs + shortName, QrLib); }
const TypeInfo tInt32 = TypeInfo::primitiveType(PrimitiveType::Int32);
const TypeInfo tDouble = TypeInfo::primitiveType(PrimitiveType::Double);
const TypeInfo tBool = TypeInfo::primitiveType(PrimitiveType::Boolean);
const TypeInfo tDateTime = TypeInfo::primitiveType(PrimitiveType::DateTime);
const TypeInfo tUInt32 = TypeInfo::primitiveType(PrimitiveType::UInt32);

QColor argb(const Object& o, const QString& name) { return fr::colorFromArgbInt(static_cast<int32_t>(o.getInt64(name))); }

// ===========================================================================
// NRBF graph -> FastRoute objects (C# deserialization constructors / field deserialization)
// ===========================================================================
class GraphReader {
public:
    DocumentPtr readDocument(const Object& d) {
        auto doc = std::make_shared<Document>();
        if (auto m = d.getObject(QStringLiteral("map"))) doc->setMap(readMap(*m));
        if (auto s = d.getObject(QStringLiteral("settings"))) doc->setSettingsRaw(readDocumentSettings(*s));
        auto sessions = std::make_shared<SessionCollection>();
        for (const Value& v : listItems(d.get(QStringLiteral("sessions")).object() ? d.getObject(QStringLiteral("sessions"))->get(QStringLiteral("sessions")) : Value()))
            if (auto so = v.object()) sessions->add(readSession(*so));
        doc->setSessions(sessions);
        if (auto po = d.getObject(QStringLiteral("projectionOrigin"))) doc->setProjectionOrigin(readLongLat(*po));
        if (auto pr = d.getObject(QStringLiteral("properties"))) {
            auto p = std::make_shared<DocumentProperties>();
            p->setName(pr->getString(QStringLiteral("<Name>k__BackingField")));
            doc->setProperties(p);
        }
        return doc;
    }

private:
    static LongLat readLongLat(const Object& o) {
        LongLat ll;
        ll.setRaw(o.getDouble(QStringLiteral("longitude")), o.getDouble(QStringLiteral("latitude")));
        return ll;
    }

    static MapPtr readMap(const Object& m) {
        const QString source = m.getString(QStringLiteral("source"));
        const auto sourceType = static_cast<MapSourceType>(m.getEnum(QStringLiteral("sourceType")));
        const auto storageType = static_cast<MapStorageType>(m.getEnum(QStringLiteral("storageType")));
        QByteArray rawData;
        QImage image;
        if (storageType == MapStorageType::Inline) {
            rawData = m.getBytes(QStringLiteral("rawData"));
            if (rawData.isEmpty()) {
                const QByteArray bmp = m.getBitmapData(QStringLiteral("image"));
                if (!bmp.isEmpty()) image = loadImage(bmp).image;
            }
        }
        return Map::fromSerializedData(source, sourceType, storageType, rawData, image);
    }

    static GeneralMatrix readMatrix(const Object& o) {
        const int m = o.getInt(QStringLiteral("m")), n = o.getInt(QStringLiteral("n"));
        GeneralMatrix g(m, n);
        const auto rows = o.getList(QStringLiteral("a"));
        for (int i = 0; i < m && i < static_cast<int>(rows.size()); ++i) {
            const auto cols = listItems(rows[static_cast<size_t>(i)]);
            for (int j = 0; j < n && j < static_cast<int>(cols.size()); ++j) g.setElement(i, j, cols[static_cast<size_t>(j)].toDouble());
        }
        return g;
    }

    static Interval readInterval(const Object& o) { return Interval(o.getDouble(QStringLiteral("start")), o.getDouble(QStringLiteral("end"))); }

    static GradientPtr readGradient(const Object& o) {
        auto g = std::make_shared<Gradient>();
        const auto colors = o.getList(QStringLiteral("colors"));
        const auto locations = o.getList(QStringLiteral("locations"));
        std::vector<GradientColorEntryPtr> entries;
        for (size_t i = 0; i < colors.size() && i < locations.size(); ++i)
            entries.push_back(std::make_shared<GradientColorEntry>(fr::colorFromArgbInt(static_cast<int32_t>(colors[i].toInt64())),
                                                                   locations[i].toDouble()));
        g->setColorEntries(entries);
        g->setName(o.getString(QStringLiteral("name")));
        return g;
    }

    static RouteLineSettingsPtr readRouteLineSettings(const Object& o) {
        auto r = std::make_shared<RouteLineSettings>();
        if (auto cr = o.getObject(QStringLiteral("colorRange"))) {
            GradientPtr g = cr->getObject(QStringLiteral("gradient")) ? readGradient(*cr->getObject(QStringLiteral("gradient"))) : nullptr;
            r->setColorRange(std::make_shared<ColorRange>(g, cr->getDouble(QStringLiteral("startValue")), cr->getDouble(QStringLiteral("endValue"))));
        }
        r->setWidth(o.getDouble(QStringLiteral("width")));
        r->setMaskColor(argb(o, QStringLiteral("maskColor")));
        r->setMaskWidth(o.getDouble(QStringLiteral("maskWidth")));
        r->setMaskVisible(o.getBool(QStringLiteral("maskVisible")));
        r->setAlphaAdjustment(o.getDouble(QStringLiteral("alphaAdjustment")));
        if (o.members.size() > 6) {
            r->setMonochromeColor(argb(o, QStringLiteral("monochromeColor")));
            r->setMonochromeWidth(o.getDouble(QStringLiteral("monochromeWidth")));
        } else {
            r->setMonochromeColor(RouteLineSettings::legacyDefaultMonochromeColor());
            r->setMonochromeWidth(3.0);
        }
        return r;
    }

    IMarkerDrawerPtr readMarkerDrawer(const ObjectPtr& o) {
        if (!o) return nullptr;
        auto it = drawers_.find(o.get());
        if (it != drawers_.end()) return it->second;
        IMarkerDrawerPtr d;
        const QString cls = o->shortClassName();
        if (cls == QLatin1String("CircleDrawer"))
            d = std::make_shared<CircleDrawer>(argb(*o, QStringLiteral("color")), o->getDouble(QStringLiteral("radius")),
                                               o->getDouble(QStringLiteral("lineWidth")));
        else if (cls == QLatin1String("DiscDrawer"))
            d = std::make_shared<DiscDrawer>(argb(*o, QStringLiteral("color")), o->getDouble(QStringLiteral("radius")));
        else if (cls == QLatin1String("DiscAndCircleDrawer"))
            d = std::make_shared<DiscAndCircleDrawer>(argb(*o, QStringLiteral("innerColor")), o->getDouble(QStringLiteral("innerRadius")),
                                                      argb(*o, QStringLiteral("outerColor")), o->getDouble(QStringLiteral("outerRadius")),
                                                      o->getDouble(QStringLiteral("outerLineWidth")));
        drawers_[o.get()] = d;
        return d;
    }

    SessionSettingsPtr readSessionSettings(const ObjectPtr& o) {
        if (!o) return nullptr;
        auto it = sessionSettings_.find(o.get());
        if (it != sessionSettings_.end()) return it->second;
        auto s = std::make_shared<SessionSettings>();
        sessionSettings_[o.get()] = s;
        if (auto si = o->getObject(QStringLiteral("speedSmoothingInterval"))) s->setSpeedSmoothingInterval(readInterval(*si));
        const Value& sm = o->get(QStringLiteral("smoothingIntervals"));
        if (sm.isNull()) {
            s->setSmoothingIntervalsNull();  // getter recreates the defaults like the C# property
        } else {
            SessionSettings::SmoothingIntervalMap m;
            for (const auto& [k, v] : dictionaryEntries(sm))
                if (auto io = v.object()) m[static_cast<WaypointAttribute>(enumValue(k))] = readInterval(*io);
            s->setSmoothingIntervals(m);
        }
        if (o->has(QStringLiteral("routeLineSettingsCollection"))) {
            SessionSettings::RouteLineSettingsMap m;
            for (const auto& [k, v] : o->getDictionary(QStringLiteral("routeLineSettingsCollection")))
                if (auto rl = v.object()) m[static_cast<WaypointAttribute>(enumValue(k))] = readRouteLineSettings(*rl);
            s->setRouteLineSettingsCollection(m);
        }
        if (o->has(QStringLiteral("markerDrawers"))) {
            SessionSettings::MarkerDrawerMap m;
            for (const auto& [k, v] : o->getDictionary(QStringLiteral("markerDrawers")))
                if (auto d = readMarkerDrawer(v.object())) m[static_cast<MarkerType>(enumValue(k))] = d;
            s->setMarkerDrawers(m);
        }
        // Missing in old files -> 0 (UpdateDocumentToCurrentVersion sets 45).
        s->setCircleTimeRadius(o->getDouble(QStringLiteral("circleTimeRadius"), 0.0));
        return s;
    }

    DocumentSettingsPtr readDocumentSettings(const Object& o) {
        auto ds = std::make_shared<DocumentSettings>();
        if (auto dss = readSessionSettings(o.getObject(QStringLiteral("defaultSessionSettings")))) ds->setDefaultSessionSettings(dss);
        if (o.has(QStringLiteral("colorRangeIntervalSliderSettings"))) {
            DocumentSettings::ColorRangeIntervalSliderSettingsMap m;
            for (const auto& [k, v] : o.getDictionary(QStringLiteral("colorRangeIntervalSliderSettings")))
                if (auto c = v.object())
                    m[static_cast<WaypointAttribute>(enumValue(k))] =
                        std::make_shared<ColorRangeIntervalSliderSettings>(c->getDouble(QStringLiteral("minValue")), c->getDouble(QStringLiteral("maxValue")));
            ds->setColorRangeIntervalSliderSettings(m);
        }
        if (o.has(QStringLiteral("lapHistogramSettings"))) {
            DocumentSettings::LapHistogramSettingsMap m;
            for (const auto& [k, v] : o.getDictionary(QStringLiteral("lapHistogramSettings")))
                if (auto c = v.object())
                    m[static_cast<WaypointAttribute>(enumValue(k))] = std::make_shared<LapHistogramSettings>(c->getDouble(QStringLiteral("binWidth")));
            ds->setLapHistogramSettings(m);
        }
        return ds;
    }

    static WaypointPtr readWaypoint(const Object& o) {
        auto w = std::make_shared<Waypoint>();
        w->setAltitude(o.getNullableDouble(QStringLiteral("altitude")));
        w->setHeartRate(o.getNullableDouble(QStringLiteral("heartRate")));
        if (auto ll = o.getObject(QStringLiteral("longLat"))) w->setLongLat(readLongLat(*ll));
        w->setTime(o.getDateTime(QStringLiteral("time")));
        const Value mrs = unwrapNullable(o.get(QStringLiteral("mapReadingState")));
        if (!mrs.isNull()) w->setMapReadingState(static_cast<MapReadingState>(enumValue(mrs)));
        return w;
    }

    static RoutePtr readRoute(const Object& o) {
        std::vector<RouteSegmentPtr> segments;
        for (const Value& sv : o.getList(QStringLiteral("segments"))) {
            auto so = sv.object();
            if (!so) continue;
            auto seg = std::make_shared<RouteSegment>();
            const auto wps = so->getList(QStringLiteral("waypoints"));
            seg->waypoints().reserve(wps.size());
            for (const Value& wv : wps)
                if (auto wo = wv.object()) seg->waypoints().push_back(readWaypoint(*wo));
            segments.push_back(seg);
        }
        return std::make_shared<Route>(segments);
    }

    SessionPtr readSession(const Object& o) {
        auto s = std::make_shared<Session>();
        if (auto si = o.getObject(QStringLiteral("sessionInfo"))) {
            auto info = std::make_shared<SessionInfo>();
            if (auto p = si->getObject(QStringLiteral("person"))) {
                auto person = std::make_shared<SessionPerson>();
                person->setName(p->getString(QStringLiteral("<Name>k__BackingField")));
                person->setClub(p->getString(QStringLiteral("<Club>k__BackingField")));
                person->setId(static_cast<uint32_t>(p->getInt64(QStringLiteral("<Id>k__BackingField"))));
                info->setPerson(person);
            } else {
                info->setPerson(nullptr);
            }
            info->setDescription(si->getString(QStringLiteral("description")));
            s->setSessionInfo(info);
        } else if (o.has(QStringLiteral("sessionInfo"))) {
            s->setSessionInfo(nullptr);
        }
        if (auto r = o.getObject(QStringLiteral("route"))) s->setRoute(readRoute(*r));
        if (auto po = o.getObject(QStringLiteral("projectionOrigin"))) s->setProjectionOrigin(readLongLat(*po));
        if (auto m = o.getObject(QStringLiteral("initialTransformationMatrix"))) s->setInitialTransformationMatrix(readMatrix(*m));
        auto laps = std::make_shared<LapCollection>();
        if (auto lc = o.getObject(QStringLiteral("laps"))) {
            for (const Value& lv : listItems(lc->get(QStringLiteral("laps")))) {
                auto lo = lv.object();
                if (!lo) continue;
                laps->add(std::make_shared<Lap>(lo->getDateTime(QStringLiteral("time")), static_cast<LapType>(lo->getEnum(QStringLiteral("lapType"))),
                                                lo->getString(QStringLiteral("description"))));
            }
        }
        s->setLaps(laps);
        if (auto hc = o.getObject(QStringLiteral("handles"))) {
            for (const Value& hv : listItems(hc->get(QStringLiteral("handles")))) {
                auto ho = hv.object();
                if (!ho) continue;
                auto h = std::make_shared<Handle>();
                if (auto m = ho->getObject(QStringLiteral("transformationMatrix"))) h->setTransformationMatrix(readMatrix(*m));
                if (auto pl = ho->getObject(QStringLiteral("parameterizedLocation")))
                    h->setParameterizedLocation(ParameterizedLocation(pl->getInt(QStringLiteral("segmentIndex")), pl->getDouble(QStringLiteral("value"))));
                if (auto p = ho->getObject(QStringLiteral("location"))) h->setLocation(PointD(p->getDouble(QStringLiteral("x")), p->getDouble(QStringLiteral("y"))));
                h->setMarkerDrawer(readMarkerDrawer(ho->getObject(QStringLiteral("markerDrawer"))));
                h->setType(static_cast<Handle::HandleType>(ho->getEnum(QStringLiteral("type"))));
                s->handleCollection().add(h);
            }
        }
        if (auto ss = readSessionSettings(o.getObject(QStringLiteral("settings")))) s->setSettingsRaw(ss);
        return s;
    }

    std::unordered_map<const Object*, IMarkerDrawerPtr> drawers_;
    std::unordered_map<const Object*, SessionSettingsPtr> sessionSettings_;
};

// ===========================================================================
// FastRoute objects -> NRBF graph (what QuickRoute 2.4 / CLR 2.0 BinaryFormatter writes)
// ===========================================================================
class GraphWriter {
public:
    Value writeDocument(const Document& doc) {
        auto d = qrObject(QStringLiteral("Document"));
        d->set(QStringLiteral("map"), writeMap(doc.map()), qrType(QStringLiteral("Map")));
        d->set(QStringLiteral("settings"), writeDocumentSettings(doc.settings()), qrType(QStringLiteral("DocumentSettings")));
        auto sc = qrObject(QStringLiteral("SessionCollection"));
        std::vector<Value> sessions;
        if (doc.sessions())
            for (const auto& s : *doc.sessions()) sessions.push_back(writeSession(*s));
        sc->set(QStringLiteral("sessions"), makeList(qrType(QStringLiteral("Session")), aqn(QStringLiteral("Session")), sessions),
                TypeInfo::systemClass(QStringLiteral("System.Collections.Generic.List`1[%1]").arg(aqn(QStringLiteral("Session")))));
        d->set(QStringLiteral("sessions"), Value::fromObject(sc), qrType(QStringLiteral("SessionCollection")));
        d->set(QStringLiteral("projectionOrigin"), doc.projectionOrigin() ? writeLongLat(*doc.projectionOrigin()) : Value(),
               qrType(QStringLiteral("LongLat")));
        Value props;
        if (const auto& p = doc.propertiesRaw()) {
            auto po = qrObject(QStringLiteral("DocumentProperties"));
            po->set(QStringLiteral("<Name>k__BackingField"), Value::fromString(p->name()), TypeInfo::string());
            props = Value::fromObject(po);
        }
        d->set(QStringLiteral("properties"), props, qrType(QStringLiteral("DocumentProperties")));
        return Value::fromObject(d);
    }

private:
    static ObjectPtr qrObject(const QString& shortName) { return Object::create(QrNs + shortName, QrLib); }
    static Value qrEnum(const QString& shortName, int v) { return makeEnum(QrNs + shortName, QrLib, v); }
    static Value argbValue(const QColor& c) { return Value::fromInt32(fr::colorToArgb(c)); }
    static TypeInfo nullableType(const QString& innerAqn) {
        return TypeInfo::systemClass(QStringLiteral("System.Nullable`1[%1]").arg(innerAqn));
    }

    static Value writeLongLat(const LongLat& ll) {
        auto o = qrObject(QStringLiteral("LongLat"));
        o->set(QStringLiteral("longitude"), Value::fromDouble(ll.longitude()), tDouble);
        o->set(QStringLiteral("latitude"), Value::fromDouble(ll.latitude()), tDouble);
        return Value::fromObject(o);
    }

    static Value writeMap(const MapPtr& map) {
        if (!map) return Value();
        auto o = qrObject(QStringLiteral("Map"));
        o->set(QStringLiteral("source"), Value::fromString(map->source()), map->source().isNull() ? TypeInfo::object() : TypeInfo::string());
        o->set(QStringLiteral("sourceType"), qrEnum(QStringLiteral("MapSourceType"), static_cast<int>(map->sourceType())), qrType(QStringLiteral("MapSourceType")));
        o->set(QStringLiteral("storageType"), qrEnum(QStringLiteral("MapStorageType"), static_cast<int>(map->storageType())),
               qrType(QStringLiteral("MapStorageType")));
        if (map->storageType() == MapStorageType::Inline) {
            if (!map->rawData().isEmpty()) {
                o->set(QStringLiteral("rawData"), Value::fromBytes(map->rawData()), TypeInfo::primitiveArray(PrimitiveType::Byte));
            } else {
                QByteArray png;
                QBuffer buf(&png);
                buf.open(QIODevice::WriteOnly);
                QImageWriter(&buf, "png").write(map->image());
                o->set(QStringLiteral("image"), makeBitmap(png), TypeInfo::userClass(QStringLiteral("System.Drawing.Bitmap"), SystemDrawingLibraryName));
            }
        }
        return Value::fromObject(o);
    }

    static Value writeMatrix(const GeneralMatrix& g) {
        if (g.isNull()) return Value();
        auto o = qrObject(QStringLiteral("GeneralMatrix"));
        o->set(QStringLiteral("m"), Value::fromInt32(g.rowDimension()), tInt32);
        o->set(QStringLiteral("n"), Value::fromInt32(g.columnDimension()), tInt32);
        auto rows = std::make_shared<Array>();
        rows->recordKind = Array::RecordKind::BinaryArray;
        rows->arrayType = BinaryArrayType::Jagged;
        rows->elementType = TypeInfo::primitiveArray(PrimitiveType::Double);
        for (int i = 0; i < g.rowDimension(); ++i) {
            std::vector<Value> row;
            for (int j = 0; j < g.columnDimension(); ++j) row.push_back(Value::fromDouble(g.getElement(i, j)));
            rows->items.push_back(Value::fromArray(Array::createPrimitiveArray(PrimitiveType::Double, row)));
        }
        rows->syncLength();
        o->set(QStringLiteral("a"), Value::fromArray(rows), TypeInfo::systemClass(QStringLiteral("System.Double[][]")));
        return Value::fromObject(o);
    }

    static Value writeInterval(const Interval& i) {
        auto o = qrObject(QStringLiteral("Interval"));
        o->set(QStringLiteral("start"), Value::fromDouble(i.start()), tDouble);
        o->set(QStringLiteral("end"), Value::fromDouble(i.end()), tDouble);
        return Value::fromObject(o);
    }

    Value comparer(const QString& keyShortName) {
        auto it = comparers_.find(keyShortName);
        if (it != comparers_.end()) return it->second;
        const Value c = makeObjectEqualityComparer(aqn(keyShortName));
        comparers_[keyShortName] = c;
        return c;
    }

    // Dictionary`2[[QR.key],[QR.valueGeneric]]; the KeyValuePair value is declared as the first value's class.
    Value dictionary(const QString& keyShortName, const QString& valueGenericShortName, const std::vector<std::pair<Value, Value>>& entries) {
        TypeInfo valueDeclared = qrType(valueGenericShortName);
        if (!entries.empty())
            if (auto first = entries.front().second.object()) valueDeclared = TypeInfo::classType(first->className, first->libraryName);
        return makeDictionary(qrType(keyShortName), aqn(keyShortName), valueDeclared, aqn(valueGenericShortName), entries, comparer(keyShortName));
    }
    static TypeInfo dictionaryType(const QString& key, const QString& value) {
        return TypeInfo::systemClass(QStringLiteral("System.Collections.Generic.Dictionary`2[%1,%2]").arg(aqn(key), aqn(value)));
    }

    static Value writeGradient(const GradientPtr& g) {
        if (!g) return Value();
        auto o = qrObject(QStringLiteral("Gradient"));
        std::vector<Value> colors, locations;
        for (const auto& e : g->colorEntries()) {
            colors.push_back(Value::fromInt32(fr::colorToArgb(e->color())));
            locations.push_back(Value::fromDouble(e->location()));
        }
        o->set(QStringLiteral("colors"), Value::fromArray(Array::createPrimitiveArray(PrimitiveType::Int32, colors)), TypeInfo::primitiveArray(PrimitiveType::Int32));
        o->set(QStringLiteral("locations"), Value::fromArray(Array::createPrimitiveArray(PrimitiveType::Double, locations)),
               TypeInfo::primitiveArray(PrimitiveType::Double));
        o->set(QStringLiteral("name"), Value::fromString(g->name()), TypeInfo::string());
        return Value::fromObject(o);
    }

    static Value writeRouteLineSettings(const RouteLineSettings& r) {
        auto o = qrObject(QStringLiteral("RouteLineSettings"));
        Value cr;
        if (const auto& c = r.colorRange()) {
            auto co = qrObject(QStringLiteral("ColorRange"));
            co->set(QStringLiteral("gradient"), writeGradient(c->gradient()), qrType(QStringLiteral("Gradient")));
            co->set(QStringLiteral("startValue"), Value::fromDouble(c->startValue()), tDouble);
            co->set(QStringLiteral("endValue"), Value::fromDouble(c->endValue()), tDouble);
            cr = Value::fromObject(co);
        }
        o->set(QStringLiteral("colorRange"), cr, qrType(QStringLiteral("ColorRange")));
        o->set(QStringLiteral("width"), Value::fromDouble(r.width()), tDouble);
        o->set(QStringLiteral("maskColor"), argbValue(r.maskColor()), tInt32);
        o->set(QStringLiteral("maskWidth"), Value::fromDouble(r.maskWidth()), tDouble);
        o->set(QStringLiteral("maskVisible"), Value::fromBool(r.maskVisible()), tBool);
        o->set(QStringLiteral("alphaAdjustment"), Value::fromDouble(r.alphaAdjustment()), tDouble);
        o->set(QStringLiteral("monochromeWidth"), Value::fromDouble(r.monochromeWidth()), tDouble);
        o->set(QStringLiteral("monochromeColor"), argbValue(r.monochromeColor()), tInt32);
        return Value::fromObject(o);
    }

    Value writeMarkerDrawer(const IMarkerDrawerPtr& d) {
        if (!d) return Value();
        auto it = drawers_.find(d.get());
        if (it != drawers_.end()) return it->second;
        ObjectPtr o;
        if (auto c = std::dynamic_pointer_cast<CircleDrawer>(d)) {
            o = qrObject(QStringLiteral("CircleDrawer"));
            o->set(QStringLiteral("color"), argbValue(c->color()), tInt32);
            o->set(QStringLiteral("radius"), Value::fromDouble(c->radius()), tDouble);
            o->set(QStringLiteral("lineWidth"), Value::fromDouble(c->lineWidth()), tDouble);
        } else if (auto dd = std::dynamic_pointer_cast<DiscDrawer>(d)) {
            o = qrObject(QStringLiteral("DiscDrawer"));
            o->set(QStringLiteral("color"), argbValue(dd->color()), tInt32);
            o->set(QStringLiteral("radius"), Value::fromDouble(dd->radius()), tDouble);
        } else if (auto dc = std::dynamic_pointer_cast<DiscAndCircleDrawer>(d)) {
            o = qrObject(QStringLiteral("DiscAndCircleDrawer"));
            o->set(QStringLiteral("innerColor"), argbValue(dc->innerColor()), tInt32);
            o->set(QStringLiteral("innerRadius"), Value::fromDouble(dc->innerRadius()), tDouble);
            o->set(QStringLiteral("outerColor"), argbValue(dc->outerColor()), tInt32);
            o->set(QStringLiteral("outerRadius"), Value::fromDouble(dc->outerRadius()), tDouble);
            o->set(QStringLiteral("outerLineWidth"), Value::fromDouble(dc->outerLineWidth()), tDouble);
        }
        const Value v = Value::fromObject(o);
        drawers_[d.get()] = v;
        return v;
    }

    Value writeSessionSettings(const SessionSettingsPtr& s) {
        if (!s) return Value();
        auto it = sessionSettings_.find(s.get());
        if (it != sessionSettings_.end()) return it->second;
        auto o = qrObject(QStringLiteral("SessionSettings"));
        const Value v = Value::fromObject(o);
        sessionSettings_[s.get()] = v;
        o->set(QStringLiteral("speedSmoothingInterval"), writeInterval(s->speedSmoothingInterval()), qrType(QStringLiteral("Interval")));
        std::vector<std::pair<Value, Value>> e;
        for (const auto& [k, i] : s->smoothingIntervals()) e.emplace_back(qrEnum(QStringLiteral("WaypointAttribute"), static_cast<int>(k)), writeInterval(i));
        o->set(QStringLiteral("smoothingIntervals"), dictionary(QStringLiteral("WaypointAttribute"), QStringLiteral("Interval"), e),
               dictionaryType(QStringLiteral("WaypointAttribute"), QStringLiteral("Interval")));
        e.clear();
        for (const auto& [k, r] : s->routeLineSettingsCollection())
            if (r) e.emplace_back(qrEnum(QStringLiteral("WaypointAttribute"), static_cast<int>(k)), writeRouteLineSettings(*r));
        o->set(QStringLiteral("routeLineSettingsCollection"), dictionary(QStringLiteral("WaypointAttribute"), QStringLiteral("RouteLineSettings"), e),
               dictionaryType(QStringLiteral("WaypointAttribute"), QStringLiteral("RouteLineSettings")));
        e.clear();
        for (const auto& [k, d] : s->markerDrawers())
            if (d) e.emplace_back(qrEnum(QStringLiteral("MarkerType"), static_cast<int>(k)), writeMarkerDrawer(d));
        o->set(QStringLiteral("markerDrawers"), dictionary(QStringLiteral("MarkerType"), QStringLiteral("IMarkerDrawer"), e),
               dictionaryType(QStringLiteral("MarkerType"), QStringLiteral("IMarkerDrawer")));
        o->set(QStringLiteral("circleTimeRadius"), Value::fromDouble(s->circleTimeRadius()), tDouble);
        return v;
    }

    Value writeDocumentSettings(const DocumentSettingsPtr& ds) {
        if (!ds) return Value();
        auto o = qrObject(QStringLiteral("DocumentSettings"));
        o->set(QStringLiteral("defaultSessionSettings"), writeSessionSettings(ds->defaultSessionSettings()), qrType(QStringLiteral("SessionSettings")));
        std::vector<std::pair<Value, Value>> e;
        for (const auto& [k, c] : ds->colorRangeIntervalSliderSettings()) {
            if (!c) continue;
            auto co = qrObject(QStringLiteral("ColorRangeIntervalSliderSettings"));
            co->set(QStringLiteral("minValue"), Value::fromDouble(c->minValue()), tDouble);
            co->set(QStringLiteral("maxValue"), Value::fromDouble(c->maxValue()), tDouble);
            e.emplace_back(qrEnum(QStringLiteral("WaypointAttribute"), static_cast<int>(k)), Value::fromObject(co));
        }
        o->set(QStringLiteral("colorRangeIntervalSliderSettings"),
               dictionary(QStringLiteral("WaypointAttribute"), QStringLiteral("ColorRangeIntervalSliderSettings"), e),
               dictionaryType(QStringLiteral("WaypointAttribute"), QStringLiteral("ColorRangeIntervalSliderSettings")));
        e.clear();
        for (const auto& [k, l] : ds->lapHistogramSettings()) {
            if (!l) continue;
            auto lo = qrObject(QStringLiteral("LapHistogramSettings"));
            lo->set(QStringLiteral("binWidth"), Value::fromDouble(l->binWidth()), tDouble);
            e.emplace_back(qrEnum(QStringLiteral("WaypointAttribute"), static_cast<int>(k)), Value::fromObject(lo));
        }
        o->set(QStringLiteral("lapHistogramSettings"), dictionary(QStringLiteral("WaypointAttribute"), QStringLiteral("LapHistogramSettings"), e),
               dictionaryType(QStringLiteral("WaypointAttribute"), QStringLiteral("LapHistogramSettings")));
        return Value::fromObject(o);
    }

    static Value writeWaypoint(const Waypoint& w) {
        static const TypeInfo nullableDouble = nullableType(assemblyQualifiedName(QStringLiteral("System.Double"), QString()));
        static const TypeInfo nullableMrs = nullableType(aqn(QStringLiteral("MapReadingState")));
        auto o = qrObject(QStringLiteral("Waypoint"));
        o->set(QStringLiteral("altitude"), w.altitude() ? Value::fromDouble(*w.altitude()) : Value(), nullableDouble);
        o->set(QStringLiteral("heartRate"), w.heartRate() ? Value::fromDouble(*w.heartRate()) : Value(), nullableDouble);
        o->set(QStringLiteral("longLat"), writeLongLat(w.longLat()), qrType(QStringLiteral("LongLat")));
        o->set(QStringLiteral("time"), Value::fromDateTime(w.time()), tDateTime);
        o->set(QStringLiteral("mapReadingState"),
               w.mapReadingState() ? qrEnum(QStringLiteral("MapReadingState"), static_cast<int>(*w.mapReadingState())) : Value(), nullableMrs);
        return Value::fromObject(o);
    }

    static Value writeRoute(const RoutePtr& r) {
        if (!r) return Value();
        std::vector<Value> segments;
        for (const auto& seg : r->segments()) {
            std::vector<Value> wps;
            wps.reserve(seg->waypoints().size());
            for (const auto& w : seg->waypoints()) wps.push_back(writeWaypoint(*w));
            auto so = qrObject(QStringLiteral("RouteSegment"));
            so->set(QStringLiteral("waypoints"), makeList(qrType(QStringLiteral("Waypoint")), aqn(QStringLiteral("Waypoint")), std::move(wps)),
                    TypeInfo::systemClass(QStringLiteral("System.Collections.Generic.List`1[%1]").arg(aqn(QStringLiteral("Waypoint")))));
            segments.push_back(Value::fromObject(so));
        }
        auto o = qrObject(QStringLiteral("Route"));
        o->set(QStringLiteral("segments"), makeList(qrType(QStringLiteral("RouteSegment")), aqn(QStringLiteral("RouteSegment")), std::move(segments)),
               TypeInfo::systemClass(QStringLiteral("System.Collections.Generic.List`1[%1]").arg(aqn(QStringLiteral("RouteSegment")))));
        return Value::fromObject(o);
    }

    static TypeInfo bagType(const QString& item) {
        return TypeInfo::userClass(QStringLiteral("Wintellect.PowerCollections.OrderedBag`1[%1]").arg(aqn(item)), PowerCollectionsLibraryName);
    }

    Value writeSession(const Session& s) {
        auto o = qrObject(QStringLiteral("Session"));
        const SessionInfoPtr info = s.sessionInfo();
        auto io = qrObject(QStringLiteral("SessionInfo"));
        Value person;
        if (info->person()) {
            auto po = qrObject(QStringLiteral("SessionPerson"));
            po->set(QStringLiteral("<Name>k__BackingField"), Value::fromString(info->person()->name()), TypeInfo::string());
            po->set(QStringLiteral("<Club>k__BackingField"), Value::fromString(info->person()->club()), TypeInfo::string());
            po->set(QStringLiteral("<Id>k__BackingField"), Value::fromUInt(info->person()->id(), PrimitiveType::UInt32), tUInt32);
            person = Value::fromObject(po);
        }
        io->set(QStringLiteral("person"), person, qrType(QStringLiteral("SessionPerson")));
        io->set(QStringLiteral("description"), Value::fromString(info->description()), TypeInfo::string());
        o->set(QStringLiteral("sessionInfo"), Value::fromObject(io), qrType(QStringLiteral("SessionInfo")));
        o->set(QStringLiteral("route"), writeRoute(s.route()), qrType(QStringLiteral("Route")));
        o->set(QStringLiteral("projectionOrigin"), writeLongLat(s.projectionOrigin()), qrType(QStringLiteral("LongLat")));
        o->set(QStringLiteral("initialTransformationMatrix"), writeMatrix(s.initialTransformationMatrix()), qrType(QStringLiteral("GeneralMatrix")));

        std::vector<Value> laps;
        if (s.laps())
            for (const auto& lap : *s.laps()) {
                auto lo = qrObject(QStringLiteral("Lap"));
                lo->set(QStringLiteral("time"), Value::fromDateTime(lap->time()), tDateTime);
                lo->set(QStringLiteral("lapType"), qrEnum(QStringLiteral("LapType"), static_cast<int>(lap->lapType())), qrType(QStringLiteral("LapType")));
                lo->set(QStringLiteral("description"), Value::fromString(lap->description()), TypeInfo::string());
                laps.push_back(Value::fromObject(lo));
            }
        auto lc = qrObject(QStringLiteral("LapCollection"));
        lc->set(QStringLiteral("laps"), makeOrderedBag(qrType(QStringLiteral("Lap")), aqn(QStringLiteral("Lap")), laps), bagType(QStringLiteral("Lap")));
        o->set(QStringLiteral("laps"), Value::fromObject(lc), qrType(QStringLiteral("LapCollection")));

        std::vector<Value> handles;
        for (const auto& h : s.handleCollection()) {
            auto ho = qrObject(QStringLiteral("Handle"));
            ho->set(QStringLiteral("transformationMatrix"), writeMatrix(h->transformationMatrix()), qrType(QStringLiteral("GeneralMatrix")));
            auto pl = qrObject(QStringLiteral("ParameterizedLocation"));
            pl->set(QStringLiteral("segmentIndex"), Value::fromInt32(h->parameterizedLocation().segmentIndex()), tInt32);
            pl->set(QStringLiteral("value"), Value::fromDouble(h->parameterizedLocation().value()), tDouble);
            ho->set(QStringLiteral("parameterizedLocation"), Value::fromObject(pl), qrType(QStringLiteral("ParameterizedLocation")));
            auto pt = qrObject(QStringLiteral("PointD"));
            pt->set(QStringLiteral("x"), Value::fromDouble(h->location().x), tDouble);
            pt->set(QStringLiteral("y"), Value::fromDouble(h->location().y), tDouble);
            ho->set(QStringLiteral("location"), Value::fromObject(pt), qrType(QStringLiteral("PointD")));
            const Value md = writeMarkerDrawer(h->markerDrawer());
            ho->set(QStringLiteral("markerDrawer"), md,
                    md.object() ? TypeInfo::classType(md.object()->className, md.object()->libraryName) : qrType(QStringLiteral("IMarkerDrawer")));
            ho->set(QStringLiteral("type"), qrEnum(QStringLiteral("Handle+HandleType"), static_cast<int>(h->type())), qrType(QStringLiteral("Handle+HandleType")));
            handles.push_back(Value::fromObject(ho));
        }
        auto hc = qrObject(QStringLiteral("HandleCollection"));
        hc->set(QStringLiteral("handles"), makeOrderedBag(qrType(QStringLiteral("Handle")), aqn(QStringLiteral("Handle")), handles),
                bagType(QStringLiteral("Handle")));
        o->set(QStringLiteral("handles"), Value::fromObject(hc), qrType(QStringLiteral("HandleCollection")));
        o->set(QStringLiteral("settings"), writeSessionSettings(s.settings()), qrType(QStringLiteral("SessionSettings")));
        return Value::fromObject(o);
    }

    std::unordered_map<QString, Value> comparers_;
    std::unordered_map<const void*, Value> drawers_;
    std::unordered_map<const void*, Value> sessionSettings_;
};

QByteArray readAll(const QString& fileName) {
    QFile f(fileName);
    if (!f.open(QIODevice::ReadOnly)) throw fr::Exception(QStringLiteral("Cannot open %1: %2").arg(fileName, f.errorString()));
    return f.readAll();
}

}  // namespace

DocumentPtr openQrt(const QString& fileName) {
    const Value root = readBytes(readAll(fileName));
    auto o = root.object();
    if (!o || o->shortClassName() != QLatin1String("Document"))
        throw fr::Exception(QStringLiteral("The file is not a QuickRoute document."));
    GraphReader reader;
    return reader.readDocument(*o);
}

void saveQrt(Document& doc, const QString& fileName) {
    GraphWriter writer;
    const QByteArray bytes = writeBytes(writer.writeDocument(doc));
    QSaveFile f(fileName);
    if (!f.open(QIODevice::WriteOnly)) throw fr::Exception(QStringLiteral("Cannot write %1: %2").arg(fileName, f.errorString()));
    f.write(bytes);
    if (!f.commit()) throw fr::Exception(QStringLiteral("Cannot write %1: %2").arg(fileName, f.errorString()));
}

DocumentPtr openJpeg(const QString& fileName, const DocumentSettingsPtr& settings) {
    const QByteArray bytes = readAll(fileName);
    const auto data = QuickRouteJpegExtensionData::fromJpegBytes(bytes);
    if (!data) return nullptr;
    const LoadedImage source = loadImage(bytes, fileName);
    const QRect rect = data->mapLocationAndSizeInPixels();
    QImage cropped(rect.size(), QImage::Format_ARGB32);
    cropped.fill(Qt::transparent);
    {
        QPainter p(&cropped);
        p.drawImage(QRect(QPoint(0, 0), rect.size()), source.image, rect);
    }
    // Re-encode with the quality stored in EXIF 0x5010 (default 80) and copy the property items (EXIF).
    const std::optional<ExifData> exif = ExifData::fromJpeg(bytes);
    const int quality = exif ? exif->jpegQuality().value_or(80) : 80;
    QByteArray jpeg;
    {
        QBuffer buf(&jpeg);
        buf.open(QIODevice::WriteOnly);
        QImageWriter w(&buf, "jpeg");
        w.setQuality(quality);
        w.write(cropped.convertToFormat(QImage::Format_RGB32));
    }
    if (exif) jpeg = setJpegExif(jpeg, *exif);
    auto document = std::make_shared<Document>(std::make_shared<Map>(jpeg), settings);
    document->setSessions(data->sessions() ? data->sessions() : std::make_shared<SessionCollection>());
    if (document->sessions()->count() > 0) document->setProjectionOrigin(document->sessions()->at(0)->projectionOrigin());
    document->setFileName(fileName);
    document->setFileFormat(QuickRouteFileFormat::Jpeg);
    document->initialize();
    return document;
}

std::optional<QRect> quickRouteJpegMapRect(const QByteArray& fileBytes) {
    const QByteArray payload = extractQuickRouteJpegData(fileBytes);
    if (payload.isEmpty()) return std::nullopt;
    // Only the MapLocationAndSizeInPixels record is needed: scan the top-level records.
    QRect r;
    qsizetype pos = 0;
    while (pos + 5 <= payload.size()) {
        const uint8_t tag = static_cast<uint8_t>(payload[pos]);
        quint32 len;
        std::memcpy(&len, payload.constData() + pos + 1, 4);
        pos += 5;
        if (tag == 4 && pos + 8 <= payload.size()) {
            uint16_t v[4];
            std::memcpy(v, payload.constData() + pos, 8);
            r = QRect(v[0], v[1], v[2], v[3]);
        }
        pos += len;
    }
    // FastRoute: an absent/empty rectangle is ignored (the original would create a 0x0 bitmap and fail).
    if (r.width() <= 0 || r.height() <= 0) return std::nullopt;
    return r;
}

}  // namespace fr::io
