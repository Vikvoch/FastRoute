# FastRoute code conventions (C# QuickRoute 2.4 → C++20 / Qt 6)

FastRoute re-implements QuickRoute with Qt 6 Widgets. Ported parts must match the original: same algorithms, same
numbers, same file compatibility. The original C# source is their specification:

    https://github.com/matstroeng/quickroute
      QuickRoute.BusinessEntities\   core model, importers, exporters, route properties
      QuickRoute.UI\                 main window, forms
      QuickRoute.Controls\           canvas, sliders, graph controls
      QuickRoute.Common\             utilities
      QuickRoute.Resources\          strings (generated into src/core/Strings.h)

Not ported on purpose: Publish map (DOMA), WinSplits, the donate button, direct GPS device readers
(QuickRoute.GPSDeviceReaders.*), Google Earth COM interop ("Open in Google Earth" writes a temporary KMZ and opens it
with the default program).

New parts without a counterpart in QuickRoute follow the same naming, but have no C# specification: the event database and
ORIS, the website upload, updates through GitHub, and the additional map and route formats. Their data and requests are
described in [API.md](API.md).

## Build and tests

    tools\build.cmd <build-dir> <target>
    e.g. tools\build.cmd build-core fastroute_core

Use your own build directory when several people or agents build at once. Sources are globbed (`CONFIGURE_DEPENDS`), so
new files are picked up automatically. Compiler: MinGW 13.1 by default, or MSVC 2022; Qt 6.8.3 under `QT_ROOT`
(default `%USERPROFILE%\Qt`).

Tests: add `tests\test_<module>.cpp` (QtTest, `QTEST_MAIN`, `#include "test_<module>.moc"`). Each file becomes its own
program. Run them all with `ctest --test-dir <build-dir> --output-on-failure`, or one with `-R test_<module>`.
`FR_TESTDATA_DIR` is the path of `testdata\` (personal files, git-ignored); skip a test when its files are missing.
Tests must not contact real services or touch the user's settings. Variables for local servers are in
[API.md](API.md#testing-without-the-real-services).

## Directory / namespace mapping

| C# namespace                                   | C++ namespace       | directory               |
|------------------------------------------------|---------------------|-------------------------|
| QuickRoute.BusinessEntities                    | `fr`                | src/core                |
| QuickRoute.BusinessEntities.RouteProperties    | `fr::rp`            | src/core/routeproperties|
| QuickRoute.BusinessEntities.Importers[.*]      | `fr::importers`     | src/core/importers      |
| QuickRoute.BusinessEntities.Exporters          | `fr::exporters`     | src/core/exporters      |
| QuickRoute.BusinessEntities.Actions            | `fr::actions`       | src/core/actions        |
| QuickRoute.BusinessEntities.Numeric            | `fr::numeric`       | src/core/numeric        |
| QuickRoute.Common                              | `fr`                | src/core                |
| file formats (.qrt NRBF, JPEG ext, EXIF, image loading) | `fr::io`   | src/io                  |
| (new) event database                           | `fr::database`      | src/core/EventDatabase, EventDetails |
| (new) ORIS                                     | `fr::oris`          | src/core/OrisEvents     |
| (new) updates                                  | `fr::update`        | src/core/UpdateInfo     |
| QuickRoute.UI.*, QuickRoute.Controls.*         | `fr::ui`            | src/ui (widgets/, dialogs/) |

One class per `ClassName.h` / `ClassName.cpp` (small related enums/structs may share a header).
Include paths are relative to `src/`: `#include "core/Route.h"`.

## Naming (deterministic, so modules can be written in parallel)

* Types keep their C# names: `Route`, `SessionSettings`, `AdjustedRoute`.
* **Every member function and property accessor is lowerCamelCase** of the C# name:
  * method `GetParameterizedLocationFromTime(...)` → `getParameterizedLocationFromTime(...)`
  * property getter `Route.Segments` → `segments()`; setter → `setSegments(v)`
  * bool property `IsNode` → `isNode()`
  * static method `Document.Open(...)` → `Document::open(...)`
  * enum members keep PascalCase: `WaypointAttribute::HeartRate`, `LapType::Start` (`enum class`).
* Private fields: `name_` (C# `private Route route;` → `RoutePtr route_;`).
* Overloads stay overloads. Default arguments allowed where C# had chained overloads.
* Getters returning containers / objects return `const T&` plus a non-const `T&` overload when the C#
  code mutates through the property (e.g. `route->segments().push_back(...)`).

## Value types vs reference types

Value types (copied, compared by value; nullable ones become `std::optional<T>`):
`DateTime`, `TimeSpan`, `PointD`, `SizeD`, `RectangleD`, `LongLat`, `Interval`,
`ParameterizedLocation` (`OptPL` = `std::optional<ParameterizedLocation>`), `GeneralMatrix`,
`QColor`, all enums. These live in `core/Foundation.h` and `core/GeneralMatrix.h`.

Careful: when C# code mutates one of these through a reference held elsewhere (e.g.
`AdjustFrameToImage(frame, ...)` changes `frame`), pass a non-const reference.

**Every other C# class is a reference type → `std::shared_ptr<T>`**, with aliases
`using RoutePtr = std::shared_ptr<Route>;` declared in `core/Fwd.h`. `null` → `nullptr`.
Object identity matters (e.g. `segments.Remove(waypoint)` removes that exact object) — compare pointers.
C# classes that derive from `List<T>` (LapCollection, SessionCollection, HandleCollection, ...) derive
from `std::vector<std::shared_ptr<T>>` and add their extra methods.
Interfaces (`IMarkerDrawer`, `IAction`, `IRouteFileImporter`, ...) → abstract classes with virtual
functions, held by `shared_ptr`.
`ICloneable.Clone()` / `Copy()` → `clone()` / `copy()` returning `std::shared_ptr<T>` (deep where C# was deep).

## Type mapping

| C#                               | C++                                                   |
|----------------------------------|-------------------------------------------------------|
| string                           | `QString`                                             |
| double?, int?, bool?             | `std::optional<double>` ...                           |
| List<T>                          | `std::vector<T>`                                      |
| Dictionary<K,V>                  | `std::map<K,V>` (enum keys are fine)                  |
| OrderedBag<DateTime> (PowerCollections) | `std::vector<DateTime>` kept sorted            |
| Pair<A,B>                        | `std::pair<A,B>`                                      |
| DateTime / TimeSpan              | `fr::DateTime` / `fr::TimeSpan` (tick-exact, see Foundation.h) |
| decimal                          | `long double` (only used for tick arithmetic)         |
| Color                            | `QColor` — NOTE `Color.FromArgb(a,r,g,b)` → `fr::colorFromArgb(a,r,g,b)` |
| Bitmap / Image                   | `QImage` (Format_ARGB32_Premultiplied for drawing)    |
| Graphics                         | `QPainter`                                            |
| GraphicsPath                     | `QPainterPath` (FillMode.Winding → `Qt::WindingFill`) |
| Pen / Brush / SolidBrush         | `QPen` / `QBrush`                                     |
| Point/PointF/Size/Rectangle(F)   | `QPoint`/`QPointF`/`QSize`/`QRect(F)`                 |
| Matrix (System.Drawing.Drawing2D)| `QTransform`                                          |
| Font / StringFormat              | `QFont` / `Qt::Alignment` flags                       |
| XmlTextReader/XmlWriter/XmlDocument | `QXmlStreamReader` / `QXmlStreamWriter` / `QDomDocument` is not available — use stream reader/writer |
| Stream / FileStream / MemoryStream | `QIODevice` / `QFile` / `QBuffer` + `QByteArray`    |
| BinaryReader                     | `QDataStream` with `setByteOrder(LittleEndian)` + `setFloatingPointPrecision(DoublePrecision)` |
| Exception                        | `throw fr::Exception(QString)`                        |
| event EventHandler<T>            | `fr::Event<Args...>` (core/Event.h) in core; Qt signals in UI (QObject) |
| `x.ToString("0.0")`              | `fr::formatNumber(x, "0.0")`                          |
| `string.Format(fmt, a, b)`       | `fr::format(fmt, a, b)`                               |
| `Strings.Foo` (resources)        | `fr::Strings::Foo()`  (core/Strings.h)                |
| Math.X                           | `std::x` (`Math.Round` = banker's rounding → `std::nearbyint`; `Convert.ToInt32(double)` is also banker's) |
| `(int)x` cast of double          | `static_cast<int>(x)` (truncation, same as C#)        |

GDI+ angle conventions: `AddArc(rect, startAngle, sweepAngle)` uses degrees clockwise from +x in a
y-down space; `QPainterPath::arcTo` uses degrees counter-clockwise — negate both angles
(`path.arcTo(rect, -start, -sweep)`). `GraphicsPath.AddLine` connects to the previous figure point; use
`lineTo` (and `moveTo` for the first point of a figure).

## Faithfulness rules (ported code)

* Port algorithms line-by-line, including quirks. Decompiler artefacts (goto, `num3` names) should be
  rewritten into readable code with meaningful names, but the logic must not change.
* Keep the original public API surface for anything other modules use.
* Mark deliberate differences and fixes with a `// FastRoute:` comment.
* The WinForms designer code (`InitializeComponent`) is the reference for the defaults, labels and shortcuts of ported
  dialogs. The layout follows the UI rules in [AGENTS.md](../AGENTS.md#ui).
* Third-party code (PowerCollections, Ionic.Zip, log4net) is NOT ported: use STL / miniz / qDebug.
