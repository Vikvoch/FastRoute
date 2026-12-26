// Core data model tests (Route, Session, adjustment handles, rendering).
#include <QtTest>

#include <QFile>
#include <QImage>
#include <QPainter>
#include <QXmlStreamReader>

#include "core/AdjustedRoute.h"
#include "core/Handle.h"
#include "core/Lap.h"
#include "core/LapCollection.h"
#include "core/LinearAlgebraUtil.h"
#include "core/Route.h"
#include "core/RouteSegment.h"
#include "core/Session.h"
#include "core/SessionSettings.h"
#include "core/Waypoint.h"
#include "core/actions/CutRouteAction.h"

using namespace fr;

namespace {

const DateTime T0(2020, 4, 4, 12, 0, 0, 0, DateTimeKind::Utc);

// Two segments heading north, ~100 m between waypoints, 10 s apart.
RoutePtr createSyntheticRoute() {
    std::vector<RouteSegmentPtr> segments;
    for (int s = 0; s < 2; s++) {
        auto segment = std::make_shared<RouteSegment>();
        for (int i = 0; i < 5; i++) {
            const int n = s * 6 + i;  // gap of one interval between the segments
            segment->waypoints().push_back(std::make_shared<Waypoint>(T0.addSeconds(10.0 * n), LongLat(16.0 + 0.0002 * s, 50.0 + 0.0009 * n),
                                                                      300.0 + n, 150.0 + n, std::nullopt));
        }
        segments.push_back(segment);
    }
    return std::make_shared<Route>(segments);
}

LapCollectionPtr createLaps(const Route& route) {
    auto laps = std::make_shared<LapCollection>();
    laps->add(std::make_shared<Lap>(route.firstWaypoint()->time(), LapType::Start));
    laps->add(std::make_shared<Lap>(route.lastWaypoint()->time(), LapType::Stop));
    return laps;
}

int countPaintedPixels(const QImage& image) {
    int count = 0;
    for (int y = 0; y < image.height(); y++)
        for (int x = 0; x < image.width(); x++)
            if (qAlpha(image.pixel(x, y)) > 0) count++;
    return count;
}

}  // namespace

class CoreTests : public QObject {
    Q_OBJECT
private slots:
    void routeAttributes() {
        RoutePtr route = createSyntheticRoute();
        route->initialize();
        const WaypointPtr last0 = route->segments()[0]->lastWaypoint();
        const double distance = last0->attributes().at(WaypointAttribute::Distance).value();
        QVERIFY2(std::abs(distance - 400.3) < 2.0, qPrintable(QString::number(distance)));
        QCOMPARE(last0->attributes().at(WaypointAttribute::ElapsedTime).value(), 40.0);
        const double speed = route->segments()[0]->waypoints()[2]->attributes().at(WaypointAttribute::Speed).value();
        QVERIFY2(std::abs(speed - 36.0) < 0.5, qPrintable(QString::number(speed)));  // km/h
        const double pace = route->segments()[0]->waypoints()[2]->attributes().at(WaypointAttribute::Pace).value();
        QVERIFY(std::abs(pace - 100.0) < 2.0);  // s/km
        // Distance/elapsed time continue over the segment gap without adding the gap itself.
        const WaypointPtr last = route->lastWaypoint();
        QCOMPARE(last->attributes().at(WaypointAttribute::ElapsedTime).value(), 80.0);
        QVERIFY(route->containsWaypointAttribute(WaypointAttribute::HeartRate));
        QVERIFY(!route->containsWaypointAttribute(WaypointAttribute::MapReadingDuration));
        QCOMPARE(route->getAttributeFromParameterizedLocation(WaypointAttribute::HeartRate, ParameterizedLocation(0, 1.5)).value(), 151.5);
    }

    void parameterizedLocationFromTime() {
        RoutePtr route = createSyntheticRoute();
        route->initialize();
        const OptPL pl = route->getParameterizedLocationFromTime(T0.addSeconds(15));
        QVERIFY(pl.has_value());
        QCOMPARE(pl->segmentIndex(), 0);
        QCOMPARE(pl->value(), 1.5);
        QCOMPARE(route->getTimeFromParameterizedLocation(*pl).ticks(), T0.addSeconds(15).ticks());
        const OptPL pl2 = route->getParameterizedLocationFromTime(T0.addSeconds(75));
        QCOMPARE(pl2->segmentIndex(), 1);
        QCOMPARE(pl2->value(), 1.5);
        QCOMPARE(route->getTimeFromParameterizedLocation(*pl2).ticks(), T0.addSeconds(75).ticks());
        // Gap between segments: non-strict -> start of next segment, strict -> null.
        QCOMPARE(route->getParameterizedLocationFromTime(T0.addSeconds(50))->segmentIndex(), 1);
        QVERIFY(!route->getParameterizedLocationFromTime(T0.addSeconds(50), true).has_value());
        // Initial guess search gives the same result.
        const OptPL pl3 = route->getParameterizedLocationFromTime(T0.addSeconds(33), ParameterizedLocation(0, 0), ParameterizedLocation::Direction::Forward);
        QCOMPARE(pl3->value(), 3.3);
        const LongLat ll = route->getLocationFromParameterizedLocation(*pl);
        QVERIFY(std::abs(ll.latitude() - (50.0 + 0.0009 * 1.5)) < 1e-12);
    }

    void cutAndUncut() {
        try {
            cutAndUncutImpl();
        } catch (const std::exception& e) {
            QFAIL(e.what());
        }
    }

    void sessionAdjustmentAndRendering() {
        try {
            sessionImpl();
        } catch (const std::exception& e) {
            QFAIL(qPrintable(step_ + QStringLiteral(": ") + QString::fromUtf8(e.what())));
        }
    }

    void gpxRoute() {
        try {
            gpxImpl();
        } catch (const std::exception& e) {
            QFAIL(e.what());
        }
    }

private:
    QString step_;

    void cutAndUncutImpl() {
        RoutePtr route = createSyntheticRoute();
        // Like in QuickRoute, waypoints can only be interpolated once lap based attributes exist (needs >= 2 lap times).
        route->setLapTimes({route->firstWaypoint()->time(), route->lastWaypoint()->time()});
        route->initialize();
        auto data = route->cut(ParameterizedLocation(0, 2.5), CutType::Before);
        QCOMPARE(route->firstWaypoint()->time().ticks(), T0.addSeconds(25).ticks());
        QCOMPARE(static_cast<int>(route->segments()[0]->waypoints().size()), 3);
        route->unCut(*data);
        QCOMPARE(static_cast<int>(route->segments()[0]->waypoints().size()), 5);
        QCOMPARE(route->firstWaypoint()->time().ticks(), T0.ticks());

        auto data2 = route->cut(ParameterizedLocation(0, 3.0), CutType::After);
        QCOMPARE(static_cast<int>(route->segments().size()), 1);
        QCOMPARE(route->lastWaypoint()->time().ticks(), T0.addSeconds(30).ticks());
        route->unCut(*data2);
        QCOMPARE(static_cast<int>(route->segments().size()), 2);
        QCOMPARE(route->lastWaypoint()->time().ticks(), T0.addSeconds(100).ticks());
    }

    void sessionImpl() {
        RoutePtr route = createSyntheticRoute();
        auto session = std::make_shared<Session>(route, createLaps(*route), QSize(1000, 1000), std::make_shared<SessionSettings>());
        const AdjustedRoutePtr adjusted = session->adjustedRoute();
        QCOMPARE(static_cast<int>(adjusted->segments().size()), 2);
        QCOMPARE(static_cast<int>(adjusted->segments()[0]->waypoints().size()), 5);
        for (const auto& w : adjusted->getAllWaypoints()) {
            QVERIFY(w->location().x >= 124.0 && w->location().x <= 876.0);
            QVERIFY(w->location().y >= 124.0 && w->location().y <= 876.0);
        }
        // North is up: the last waypoint is above the first one.
        QVERIFY(adjusted->segments()[1]->lastWaypoint()->location().y < adjusted->segments()[0]->firstWaypoint()->location().y);

        step_ = QStringLiteral("handle1");
        // Add a handle and move it.
        const ParameterizedLocation pl(0, 2.0);
        const PointD original = adjusted->getLocationFromParameterizedLocation(pl).value();
        auto handle = std::make_shared<Handle>(pl, original, session->getTransformationMatrixFromParameterizedLocation(pl), nullptr);
        session->addHandle(handle);
        session->updateHandle(handle);
        const GeneralMatrix before = handle->transformationMatrix();
        handle->setLocation(original + PointD(50.0, 30.0));
        session->updateHandle(handle);
        QVERIFY(!(handle->transformationMatrix() == before));
        const PointD moved = session->adjustedRoute()->getLocationFromParameterizedLocation(pl).value();
        QVERIFY(LinearAlgebraUtil::distancePointToPoint(moved, original + PointD(50.0, 30.0)) < 1e-6);

        step_ = QStringLiteral("handle2");
        // Second handle: rotation/scale between the two handles.
        const ParameterizedLocation pl2(1, 4.0);
        const PointD original2 = session->adjustedRoute()->getLocationFromParameterizedLocation(pl2).value();
        auto handle2 = std::make_shared<Handle>(pl2, original2, session->getTransformationMatrixFromParameterizedLocation(pl2), nullptr);
        session->addHandle(handle2);
        handle2->setLocation(original2 + PointD(-40.0, 0.0));
        session->updateHandle(handle2);
        QVERIFY(LinearAlgebraUtil::distancePointToPoint(session->adjustedRoute()->getLocationFromParameterizedLocation(pl2).value(),
                                                        original2 + PointD(-40.0, 0.0)) < 1e-6);
        QVERIFY(LinearAlgebraUtil::distancePointToPoint(session->adjustedRoute()->getLocationFromParameterizedLocation(pl).value(),
                                                        original + PointD(50.0, 30.0)) < 1e-6);
        QVERIFY(session->getPixelScale() > 0.0);

        step_ = QStringLiteral("render");
        // Rendering.
        for (Document::RouteDrawingMode mode : {Document::RouteDrawingMode::Simple, Document::RouteDrawingMode::Extended}) {
            for (bool secondary : {false, true}) {
                QImage image(1000, 1000, QImage::Format_ARGB32_Premultiplied);
                image.fill(Qt::transparent);
                QPainter painter(&image);
                painter.setRenderHint(QPainter::Antialiasing);
                session->drawRoute(1.0, painter, mode, WaypointAttribute::Pace,
                                   secondary ? std::optional<WaypointAttribute>(WaypointAttribute::HeartRate) : std::nullopt, nullptr);
                painter.end();
                const int painted = countPaintedPixels(image);
                QVERIFY2(painted > 1000, qPrintable(QString::number(painted)));
            }
        }

        step_ = QStringLiteral("zoomed out");
        // The line of a zoomed out map gets wider with lineZoom, in the same place; the default is the width of the original.
        for (Document::RouteDrawingMode mode : {Document::RouteDrawingMode::Simple, Document::RouteDrawingMode::Extended}) {
            const auto draw = [&](std::optional<double> lineZoom) {
                QImage image(250, 250, QImage::Format_ARGB32_Premultiplied);
                image.fill(Qt::transparent);
                QPainter painter(&image);
                painter.setRenderHint(QPainter::Antialiasing);
                session->drawRoute(0.25, painter, mode, WaypointAttribute::Pace, std::nullopt, nullptr, lineZoom);
                return image;
            };
            const QImage thin = draw(std::nullopt);
            const QImage wide = draw(1.0);
            QCOMPARE(draw(0.25), thin);
            QVERIFY(countPaintedPixels(wide) > countPaintedPixels(thin) * 3 / 2);
            for (int y = 0; y < thin.height(); y++)
                for (int x = 0; x < thin.width(); x++)
                    if (qAlpha(thin.pixel(x, y)) > 128) QVERIFY(qAlpha(wide.pixel(x, y)) > 128);
        }

        step_ = QStringLiteral("cut");
        // Cut action round trip through the session.
        actions::CutRouteAction cut(session, ParameterizedLocation(0, 1.0), CutType::Before);
        cut.execute();
        QCOMPARE(route->firstWaypoint()->time().ticks(), T0.addSeconds(10).ticks());
        cut.undo();
        QCOMPARE(route->firstWaypoint()->time().ticks(), T0.ticks());
        QCOMPARE(session->handles().size(), size_t(2));
    }

    void gpxImpl() {
        QFile file(QStringLiteral(FR_TESTDATA_DIR) + QStringLiteral("/choceň.gpx"));
        if (!file.exists()) QSKIP("test data not available");
        QVERIFY(file.open(QIODevice::ReadOnly));
        QXmlStreamReader reader(&file);
        auto segment = std::make_shared<RouteSegment>();
        WaypointPtr current;
        while (!reader.atEnd()) {
            reader.readNext();
            if (reader.isStartElement()) {
                if (reader.name() == QLatin1String("trkpt")) {
                    current = std::make_shared<Waypoint>();
                    current->setLongLat(LongLat(reader.attributes().value(QLatin1String("lon")).toDouble(),
                                                reader.attributes().value(QLatin1String("lat")).toDouble()));
                } else if (current && reader.name() == QLatin1String("ele")) {
                    current->setAltitude(reader.readElementText().toDouble());
                } else if (current && reader.name() == QLatin1String("time")) {
                    current->setTime(DateTime::parseIso(reader.readElementText()).value());
                }
            } else if (reader.isEndElement() && reader.name() == QLatin1String("trkpt")) {
                segment->waypoints().push_back(current);
                current.reset();
            }
        }
        QVERIFY(!reader.hasError());
        QVERIFY(segment->waypoints().size() > 100);
        auto route = std::make_shared<Route>(std::vector<RouteSegmentPtr>{segment});
        auto session = std::make_shared<Session>(route, createLaps(*route), QSize(2000, 2000), std::make_shared<SessionSettings>());
        const double distance = route->lastWaypoint()->attributes().at(WaypointAttribute::Distance).value();
        qInfo("GPX: %d waypoints, distance %.1f m", static_cast<int>(segment->waypoints().size()), distance);
        QVERIFY2(distance > 4000.0 && distance < 5500.0, qPrintable(QString::number(distance)));  // Geo Tracker says 4644 m
        QVERIFY(route->containsWaypointAttribute(WaypointAttribute::Altitude));
        QVERIFY(route->lastWaypoint()->attributes().at(WaypointAttribute::DirectionDeviationToNextLap).has_value());
        const double paceStd = route->calculatePaceStandardDeviation(route->firstPL(), route->lastPL());
        QVERIFY(paceStd >= 0.0 && std::isfinite(paceStd));
        QImage image(2000, 2000, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing);
        session->drawRoute(1.0, painter, Document::RouteDrawingMode::Extended, WaypointAttribute::Pace, std::nullopt, nullptr);
        painter.end();
        QVERIFY(countPaintedPixels(image) > 5000);
        if (qEnvironmentVariableIsSet("FR_TEST_SAVE_IMAGES")) image.save(qEnvironmentVariable("FR_TEST_SAVE_IMAGES") + QStringLiteral("/gpx_route.png"));
    }
};

QTEST_MAIN(CoreTests)
#include "test_core.moc"
