# FastRoute porting conventions (C# QuickRoute 2.4 → C++20 / Qt 6)

FastRoute is a faithful re-implementation of QuickRoute in modern C++ with Qt 6 Widgets.
Behaviour must match the original (same algorithms, same numbers, same file
compatibility). The decompiled original is the specification:

    C:\Users\vikto\AppData\Local\Temp\claude\e1d751d9bb8e8c22\ccfa1a92-5e66-427b-bce8-05da74b13a68\scratchpad\decomp\
      QuickRoute.BusinessEntities\   core model, importers, exporters, route properties
      QuickRoute\                    main UI (QuickRoute.UI.*), forms
      QuickRoute.Controls\           canvas, sliders, graph controls
      QuickRoute.Common\             utilities
      QuickRoute.Resources\          strings (already generated → src/core/Strings.h)
      QuickRoute.GPSDeviceReaders.*\ device readers
      ExifWorks\                     EXIF helper

Out of scope (deliberately NOT ported): Publish map (DOMA publisher), WinSplits upload /
"Add laps from WinSplits" online, update check (NewVersionDialog / QuickRouteServer), donate button,
direct GPS device readers (QuickRoute.GPSDeviceReaders.*, Garmin USB / serial device importers), Google Earth COM interop (EARTHLib) — "Open in Google Earth" is implemented by writing a KMZ to a
temp file and opening it with the OS default handler.

## Build

    tools\build.cmd <your-build-dir> <target>
    e.g. tools\build.cmd build-core fastroute_core

Always use your OWN build directory (several workers build in parallel). Sources are globbed
(`CONFIGURE_DEPENDS`) so new files are picked up automatically.

Tests: add `tests\test_<module>.cpp` (QtTest, `QTEST_MAIN`, `#include "test_<module>.moc"`); each file
becomes its own executable `test_<module>`. Use the `FR_TESTDATA_DIR` macro to locate test files.
Build with `tools\build.cmd <dir> test_<module>`, run with Qt on PATH:
`cmd /c "set PATH=C:\Users\vikto\Qt\6.8.3\msvc2022_64\bin;%PATH% && <dir>\test_<module>.exe"`.

Do NOT run git commands that change state (commit, add, checkout, reset, stash) — the lead integrates and commits.
Only create/modify files inside the directories assigned to you (plus `core/Fwd.h` additions and your own tests).
Compiler: MSVC 2022 (C++20), Qt 6.8.3 at C:\Users\vikto\Qt\6.8.3\msvc2022_64.
Test data (personal files, git-ignored): `testdata\` (.qrt, QuickRoute .jpg, .gpx, .tcx, .fit).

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
| QuickRoute.GPSDeviceReaders.*                  | `fr::devices`       | src/devices             |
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

## Faithfulness rules

* Port algorithms line-by-line, including quirks. Decompiler artefacts (goto, `num3` names) should be
  rewritten into readable code with meaningful names, but the logic must not change.
* Keep the original public API surface for anything other modules use.
* Don't invent features; do add small fixes for genuine crashes (note them with `// FastRoute:` comments).
* WinForms designer code (`InitializeComponent`) is the UI spec: reproduce layout, control set,
  labels, defaults, tooltips, shortcuts with Qt widgets (code or .ui files).
* Third-party code (PowerCollections, Ionic.Zip, log4net) is NOT ported: use STL / miniz / qDebug.
