// Forward declarations and shared_ptr aliases for core reference types (see docs/PORTING.md).
// Add new reference types here when you introduce them.
#pragma once

#include <memory>

namespace fr {

class AdjustedRoute;
class AdjustedRouteSegment;
class AdjustedWaypoint;
class AdjustmentWaypointFactory;
class AlphaAdjustmentChange;
class Altitude;
class ApplicationSettings;
class CircleDrawer;
class ColorRange;
class ColorRangeIntervalSliderSettings;
class ColorfulHistogram;
class DashedAdjustedWaypointCreator;
class DefaultAdjustedWaypointCreator;
class DiscAndCircleDrawer;
class DiscDrawer;
class Distance;
class Document;
class DocumentProperties;
class DocumentSettings;
class DoubleUnitBase;
class ElapsedTime;
class ExternalRoutePropertyRetriever;
class FileFormatManager;
class Gradient;
class GradientColorEntry;
class Handle;
class HandleCollection;
class HeartRate;
class IUnit;
class JpegEncodingInfo;
class KmzDocument;
class Lap;
class LapCollection;
class LapHistogramSettings;
class LapInfo;
class LineGraph;
class LineGraphPoint;
class LongLatBox;
class LongLatFormatter;
class Map;
class MapReadingSimpleState;
class PngEncodingInfo;
class QuickRouteJpegExtensionData;
class Route;
class RouteAdjustmentManager;
class RouteLineSettings;
class RoutePropertyType;
class RouteSegment;
class RubberBandRectangle;
class Scale;
class Session;
class SessionCollection;
class SessionInfo;
class SessionPerson;
class SessionSettings;
class TiffEncodingInfo;
class TimeOfDay;
class Transformation;
class Waypoint;
class IAdjustedWaypointCreator;
class IImageEncodingInfo;
class IMapImageFileExporter;
class IMarkerDrawer;

using AdjustedRoutePtr = std::shared_ptr<AdjustedRoute>;
using AdjustedRouteSegmentPtr = std::shared_ptr<AdjustedRouteSegment>;
using AdjustedWaypointPtr = std::shared_ptr<AdjustedWaypoint>;
using AdjustmentWaypointFactoryPtr = std::shared_ptr<AdjustmentWaypointFactory>;
using AlphaAdjustmentChangePtr = std::shared_ptr<AlphaAdjustmentChange>;
using AltitudePtr = std::shared_ptr<Altitude>;
using ApplicationSettingsPtr = std::shared_ptr<ApplicationSettings>;
using CircleDrawerPtr = std::shared_ptr<CircleDrawer>;
using ColorRangePtr = std::shared_ptr<ColorRange>;
using ColorRangeIntervalSliderSettingsPtr = std::shared_ptr<ColorRangeIntervalSliderSettings>;
using ColorfulHistogramPtr = std::shared_ptr<ColorfulHistogram>;
using DashedAdjustedWaypointCreatorPtr = std::shared_ptr<DashedAdjustedWaypointCreator>;
using DefaultAdjustedWaypointCreatorPtr = std::shared_ptr<DefaultAdjustedWaypointCreator>;
using DiscAndCircleDrawerPtr = std::shared_ptr<DiscAndCircleDrawer>;
using DiscDrawerPtr = std::shared_ptr<DiscDrawer>;
using DistancePtr = std::shared_ptr<Distance>;
using DocumentPtr = std::shared_ptr<Document>;
using DocumentPropertiesPtr = std::shared_ptr<DocumentProperties>;
using DocumentSettingsPtr = std::shared_ptr<DocumentSettings>;
using DoubleUnitBasePtr = std::shared_ptr<DoubleUnitBase>;
using ElapsedTimePtr = std::shared_ptr<ElapsedTime>;
using ExternalRoutePropertyRetrieverPtr = std::shared_ptr<ExternalRoutePropertyRetriever>;
using FileFormatManagerPtr = std::shared_ptr<FileFormatManager>;
using GradientPtr = std::shared_ptr<Gradient>;
using GradientColorEntryPtr = std::shared_ptr<GradientColorEntry>;
using HandlePtr = std::shared_ptr<Handle>;
using HandleCollectionPtr = std::shared_ptr<HandleCollection>;
using HeartRatePtr = std::shared_ptr<HeartRate>;
using IUnitPtr = std::shared_ptr<IUnit>;
using JpegEncodingInfoPtr = std::shared_ptr<JpegEncodingInfo>;
using KmzDocumentPtr = std::shared_ptr<KmzDocument>;
using LapPtr = std::shared_ptr<Lap>;
using LapCollectionPtr = std::shared_ptr<LapCollection>;
using LapHistogramSettingsPtr = std::shared_ptr<LapHistogramSettings>;
using LapInfoPtr = std::shared_ptr<LapInfo>;
using LineGraphPtr = std::shared_ptr<LineGraph>;
using LineGraphPointPtr = std::shared_ptr<LineGraphPoint>;
using LongLatBoxPtr = std::shared_ptr<LongLatBox>;
using LongLatFormatterPtr = std::shared_ptr<LongLatFormatter>;
using MapPtr = std::shared_ptr<Map>;
using MapReadingSimpleStatePtr = std::shared_ptr<MapReadingSimpleState>;
using PngEncodingInfoPtr = std::shared_ptr<PngEncodingInfo>;
using QuickRouteJpegExtensionDataPtr = std::shared_ptr<QuickRouteJpegExtensionData>;
using RoutePtr = std::shared_ptr<Route>;
using RouteAdjustmentManagerPtr = std::shared_ptr<RouteAdjustmentManager>;
using RouteLineSettingsPtr = std::shared_ptr<RouteLineSettings>;
using RoutePropertyTypePtr = std::shared_ptr<RoutePropertyType>;
using RouteSegmentPtr = std::shared_ptr<RouteSegment>;
using RubberBandRectanglePtr = std::shared_ptr<RubberBandRectangle>;
using ScalePtr = std::shared_ptr<Scale>;
using SessionPtr = std::shared_ptr<Session>;
using SessionCollectionPtr = std::shared_ptr<SessionCollection>;
using SessionInfoPtr = std::shared_ptr<SessionInfo>;
using SessionPersonPtr = std::shared_ptr<SessionPerson>;
using SessionSettingsPtr = std::shared_ptr<SessionSettings>;
using TiffEncodingInfoPtr = std::shared_ptr<TiffEncodingInfo>;
using TimeOfDayPtr = std::shared_ptr<TimeOfDay>;
using TransformationPtr = std::shared_ptr<Transformation>;
using WaypointPtr = std::shared_ptr<Waypoint>;
using IAdjustedWaypointCreatorPtr = std::shared_ptr<IAdjustedWaypointCreator>;
using IImageEncodingInfoPtr = std::shared_ptr<IImageEncodingInfo>;
using IMapImageFileExporterPtr = std::shared_ptr<IMapImageFileExporter>;
using IMarkerDrawerPtr = std::shared_ptr<IMarkerDrawer>;
class PublishMapSettingsItem;
using PublishMapSettingsItemPtr = std::shared_ptr<PublishMapSettingsItem>;

namespace numeric {
class NumericConverter;
class IntConverter;
class TimeConverter;
class ScaleCreatorBase;
class DoubleScaleCreator;
class IntScaleCreator;
class TimeScaleCreator;
using NumericConverterPtr = std::shared_ptr<NumericConverter>;
using IntConverterPtr = std::shared_ptr<IntConverter>;
using TimeConverterPtr = std::shared_ptr<TimeConverter>;
using ScaleCreatorBasePtr = std::shared_ptr<ScaleCreatorBase>;
using DoubleScaleCreatorPtr = std::shared_ptr<DoubleScaleCreator>;
using IntScaleCreatorPtr = std::shared_ptr<IntScaleCreator>;
using TimeScaleCreatorPtr = std::shared_ptr<TimeScaleCreator>;
}  // namespace numeric

// Enums declared in their own headers (forward-declarable because of fixed underlying type).
enum class LapType : int;
enum class MapSourceType : int;
enum class MapStorageType : int;
enum class MarkerType : int;
enum class CutType : int;
enum class QuickRouteFileFormat : int;
enum class AngleStyle : int;

namespace actions {
class IAction;
class AddHandleAction;
class AddLapAction;
class AddTimeOffsetToSessionAction;
class CutRouteAction;
class DeleteHandleAction;
class DeleteLapAction;
class EditLapAction;
class MoveHandleAction;
class RotateMapAction;
class TrimRouteAndAddLapsAction;
using IActionPtr = std::shared_ptr<IAction>;
using AddHandleActionPtr = std::shared_ptr<AddHandleAction>;
using AddLapActionPtr = std::shared_ptr<AddLapAction>;
using AddTimeOffsetToSessionActionPtr = std::shared_ptr<AddTimeOffsetToSessionAction>;
using CutRouteActionPtr = std::shared_ptr<CutRouteAction>;
using DeleteHandleActionPtr = std::shared_ptr<DeleteHandleAction>;
using DeleteLapActionPtr = std::shared_ptr<DeleteLapAction>;
using EditLapActionPtr = std::shared_ptr<EditLapAction>;
using MoveHandleActionPtr = std::shared_ptr<MoveHandleAction>;
using RotateMapActionPtr = std::shared_ptr<RotateMapAction>;
using TrimRouteAndAddLapsActionPtr = std::shared_ptr<TrimRouteAndAddLapsAction>;
}  // namespace actions

}  // namespace fr
