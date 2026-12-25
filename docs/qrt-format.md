# QuickRoute file formats (.qrt, exported JPEG)

Specification for mapping QuickRoute 2.4 documents to/from FastRoute objects. Sources: the
C# code (`QuickRoute.BusinessEntities`), an inventory of four real `.qrt` files (dumped with
`fr::io::nrbf::dumpSchema` / `dumpTree`), and objects serialised by the real QuickRoute 2.4
assemblies via .NET `BinaryFormatter` (experiments run with Windows PowerShell + the installed
`C:\Program Files (x86)\QuickRoute\*.dll`).

Code: `src/io/nrbf/` (generic NRBF graph, reader, writer, dump), `src/io/DocumentIO.*` (documents),
`src/io/QuickRouteJpegExtensionData.*` (JPEG payload), `src/io/JpegSegments.*`, `src/io/Exif.*`, `src/io/ImageLoader.*`,
`src/io/KmzReader.*`. Tests: `tests/test_io.cpp`, `tests/test_documentio.cpp`.

---------------------------------------------------------------------------------------------------

## 1. Container: .NET BinaryFormatter (MS-NRBF)

* `Document.Save` = `new BinaryFormatter().Serialize(stream, document)`; `Document.OpenFromQrt` = `Deserialize`.
* File detection (`Document.GetFileFormat`): first 16 bytes `00 01 00 00 00 FF FF FF FF 01 00 00 00 00 00 00`
  (SerializationHeader record, root id 1, header id −1, version 1.0). JPEG is checked first
  (`FF D8 FF E0` + `"JFIF\0"` at offset 6), then XML (`<QuickRoute>` + `<Route>` in the first 300 chars).
* Libraries referenced (BinaryLibrary records):
  `QuickRoute.BusinessEntities, Version=2.4.0.0, Culture=neutral, PublicKeyToken=null` and
  `PowerCollections, Version=1.0.2141.24679, Culture=neutral, PublicKeyToken=null`.
  System types appear as `SystemClass` (no library); generic arguments that are system types reference
  **`mscorlib, Version=2.0.0.0`** — QuickRoute 2.4 runs on CLR 2.0. Never write `4.0.0.0` names or CLR-4-only
  types (e.g. `EnumEqualityComparer`1`): CLR 4 reads 2.0 names, CLR 2 cannot read 4.0 names.
* Record usage observed: header, BinaryLibrary, ClassWithMembersAndTypes, SystemClassWithMembersAndTypes,
  ClassWithId (repeated layouts), BinaryObjectString, MemberReference, ObjectNull, ObjectNullMultiple256,
  MemberPrimitiveTyped (boxed values), ArraySinglePrimitive (`byte[]`, `int[]`, `double[]`), BinaryArray
  (typed `T[]` and jagged `double[][]`), MessageEnd.
* Reference-type objects are written once as top-level records (breadth-first) and referenced by id;
  value types (enums, `KeyValuePair`2`, structs) are written inline with negative ids.
* **Metadata quirk:** for field-serialised classes the member *declared types* are taken from the first
  instance written (later instances reuse the layout through ClassWithId). Hence `Waypoint.heartRate` is
  declared `System.Double` in one file and `System.Nullable`1[[System.Double, mscorlib, Version=2.0.0.0…]]`
  in another. Both are accepted by .NET together with any value (boxed double or null).

### Verification status

* All four test files parse; `writeBytes(readBytes(f))` is structurally identical and byte-identical except
  for object-id numbering; the rewritten files deserialize in real .NET (`QuickRoute.BusinessEntities.dll`,
  CLR 4) with identical map size / waypoint / lap / handle counts.
* Rebuilt OrderedBags (`makeOrderedBag`) deserialize and support `Laps.Add` in .NET.
* Nullable members declared as `Nullable`1[…]` with boxed values and inline `MapReadingState` enums deserialize
  correctly in .NET.

---------------------------------------------------------------------------------------------------

## 2. Generic NRBF API (`fr::io::nrbf`)

| Item | Meaning |
|---|---|
| `Value` | null / Bool / Int / UInt / Double / Char / String / Decimal / DateTime (raw `dateData`) / TimeSpan / Bytes (`byte[]`) / Object / Array; `primitiveType()` keeps the exact NRBF type (Int16 vs Int32 …) |
| `Object` | `className`, `libraryName` (empty = system class), `members` (`name`, `value`, optional declared `TypeInfo`), `isValueType` (inline) |
| `Array` | record kind, `BinaryArrayType`, `lengths`, `lowerBounds`, `elementType`, flattened `items` |
| `readBytes / readStream` | full parser incl. forward references, all record and primitive types |
| `writeBytes / writeStream` | .NET-compatible writer (see §1); members without `TypeInfo` get `inferType(value)` |
| getters | `getDouble/getInt/getBool/getString/getDateTime/getTimeSpan/getBytes/getObject/getArray/getEnum/getNullableDouble/getList/getDictionary/getColor/getBitmapData` |
| shape helpers | `listItems` (List`1, OrderedBag`1, arrays), `orderedBagItems`, `dictionaryEntries`, `unwrapNullable`, `enumValue`, `colorFromValue` (incl. KnownColor table), `bitmapData` |
| builders | `makeEnum`, `makeList`, `makeDictionary`, `makeObjectEqualityComparer`, `makeOrderedBag`, `makeColor`, `makeBitmap`, `assemblyQualifiedName` |
| debugging | `dumpTree`, `dumpSchema`, `structurallyEqual` (`NrbfDump.h`) |

Shared objects must stay shared when writing (e.g. one `DiscDrawer` referenced by all handles, one comparer
shared by several dictionaries) — use the same `ObjectPtr`.

---------------------------------------------------------------------------------------------------

## 3. Class inventory

Notation: `QR.` = `QuickRoute.BusinessEntities.` (library `QuickRoute.BusinessEntities, Version=2.4.0.0, …`),
`SCG.` = `System.Collections.Generic.`, `PC.` = `Wintellect.PowerCollections.` (library PowerCollections),
`<T>` = `[[QR.T, QuickRoute.BusinessEntities, Version=2.4.0.0, Culture=neutral, PublicKeyToken=null]]`.
"Declared" = BinaryTypeEnum + additional info. Member order is the serialised order and must be kept.
*ISerializable* classes write exactly the listed members (`GetObjectData`); the others are serialised
field by field ([Serializable], `[NonSerialized]` fields omitted; `GlobalizedObject.globalizedProps` is NonSerialized).

### Document (root, ISerializable)

| member | declared | value |
|---|---|---|
| `map` | Class `QR.Map` | Map |
| `settings` | Class `QR.DocumentSettings` | DocumentSettings |
| `sessions` | Class `QR.SessionCollection` | SessionCollection (note: `GetObjectData` passes `typeof(List<Session>)` but the value's type wins) |
| `projectionOrigin` | Class `QR.LongLat` | LongLat |
| `properties` | Class `QR.DocumentProperties` | null in all test files (read inside try/catch) |

### Map (ISerializable)

| member | declared | value |
|---|---|---|
| `source` | Object (null) / String | file name or URL, null for inline maps |
| `sourceType` | Class `QR.MapSourceType` | enum inline: 0 FileSystem, 1 Url |
| `storageType` | Class `QR.MapStorageType` | enum inline: 0 Inline, 1 Reference |
| `rawData` | PrimitiveArray Byte | **only if Inline and rawData != null**: the original image file bytes (JPEG/PNG…) |
| `image` | Class `System.Drawing.Bitmap` (library `System.Drawing, Version=2.0.0.0, …`) | **only if Inline and rawData == null**: Bitmap object with one member `Data` (`byte[]`, PNG encoded by GDI+) |

* Reading: `rawData` via `GetValueNoThrow`; if absent fall back to `image`. Storage type Reference: load `source`
  from disk/URL (all test files: Inline + rawData).
* Writing from FastRoute: always Inline + `rawData` = `LoadedImage::compatibleBytes` (GDI+-readable bytes).
* `Map(Stream)` strips a QuickRoute JPEG header: if the image bytes contain a QuickRoute APP0 extension, the
  bitmap is cropped to `MapLocationAndSizeInPixels` (rawData keeps the full original bytes!).

### DocumentSettings (fields)

| member | declared | value |
|---|---|---|
| `defaultSessionSettings` | Class `QR.SessionSettings` | |
| `colorRangeIntervalSliderSettings` | SystemClass `SCG.Dictionary`2[<WaypointAttribute>,<ColorRangeIntervalSliderSettings>]` | |
| `lapHistogramSettings` | SystemClass `SCG.Dictionary`2[<WaypointAttribute>,<LapHistogramSettings>]` | |

### SessionCollection / Session / SessionInfo / SessionPerson (fields)

| class | member | declared | value |
|---|---|---|---|
| SessionCollection | `sessions` | SystemClass `SCG.List`1<Session>` | List |
| Session | `sessionInfo` | Class `QR.SessionInfo` | |
| | `route` | Class `QR.Route` | |
| | `projectionOrigin` | Class `QR.LongLat` | |
| | `initialTransformationMatrix` | Class `QR.GeneralMatrix` | |
| | `laps` | Class `QR.LapCollection` | |
| | `handles` | Class `QR.HandleCollection` | |
| | `settings` | Class `QR.SessionSettings` | |
| SessionInfo | `person` | Class `QR.SessionPerson` | |
| | `description` | String | |
| SessionPerson | `<Name>k__BackingField` | String | auto-property backing fields |
| | `<Club>k__BackingField` | String | |
| | `<Id>k__BackingField` | Primitive UInt32 | |
| DocumentProperties | `<Name>k__BackingField` | String | (only class member) |

### Route (ISerializable) / RouteSegment / Waypoint / LongLat (fields)

| class | member | declared | value |
|---|---|---|---|
| Route | `segments` | SystemClass `SCG.List`1<RouteSegment>` | |
| RouteSegment | `waypoints` | SystemClass `SCG.List`1<Waypoint>` | |
| Waypoint | `altitude` | SystemClass `System.Double` or `System.Nullable`1[[System.Double, mscorlib, Version=2.0.0.0, …]]` | boxed Double (MemberPrimitiveTyped) or null |
| | `heartRate` | same as altitude | boxed Double or null |
| | `longLat` | Class `QR.LongLat` | |
| | `time` | Primitive DateTime | `dateData`: ticks + kind bits (files contain **Utc**, kind 1) |
| | `mapReadingState` | SystemClass `System.Nullable`1[<MapReadingState>]` (or Class `QR.MapReadingState`) | null, or inline enum object `QR.MapReadingState {value__}` |
| LongLat | `longitude`, `latitude` | Primitive Double | raw fields (no normalisation) |

`Waypoint.attributes` is NonSerialized. Waypoints/LongLats are separate reference objects (one LongLat per waypoint).

### Laps and handles (PowerCollections OrderedBag)

| class | member | declared | value |
|---|---|---|---|
| LapCollection | `laps` | Class `PC.OrderedBag`1<Lap>` (PowerCollections) | |
| HandleCollection | `handles` | Class `PC.OrderedBag`1<Handle>` | |
| `PC.OrderedBag`1<T>` | `comparer` | SystemClass `SCG.GenericComparer`1<T>` | memberless object, **shared** with the tree |
| | `tree` | Class `PC.RedBlackTree`1<T>` | |
| `PC.RedBlackTree`1<T>` | `comparer` | SystemClass `SCG.GenericComparer`1<T>` | same object |
| | `root` | Class `PC.RedBlackTree`1+Node<T>` | |
| | `count` | Primitive Int32 | number of items |
| | `changeStamp` | Primitive Int32 | any value |
| | `stack` | Class `PC.RedBlackTree`1+Node<T>[]` | cached work array, may be null |
| `PC.RedBlackTree`1+Node<T>` | `left`, `right` | Class `PC.RedBlackTree`1+Node<T>` | |
| | `item` | Class `QR.T` | Lap / Handle |
| | `count` | Primitive UInt32 | subtree size; **bit 31 = red** |

Read with `listItems()` (in-order traversal = sorted order). Write with `makeOrderedBag(TypeInfo::userClass(T, lib),
assemblyQualifiedName(T, lib), sortedItems)` which builds a balanced valid red-black tree (verified in .NET).
Order: laps by `Lap.CompareTo` (time), handles by `Handle.CompareTo` (parameterized location).

| class | member | declared | value |
|---|---|---|---|
| Lap | `time` | Primitive DateTime | Utc |
| | `lapType` | Class `QR.LapType` | inline enum: 0 Start, 1 Lap, 2 Stop |
| | `description` | String | usually null |
| Handle | `transformationMatrix` | Class `QR.GeneralMatrix` | |
| | `parameterizedLocation` | Class `QR.ParameterizedLocation` | |
| | `location` | Class `QR.PointD` | |
| | `markerDrawer` | Class `QR.DiscDrawer` (declared = type of first value) | IMarkerDrawer object, typically one shared instance |
| | `type` | Class `QR.Handle+HandleType` | inline enum: −1 StartHandle, 0 Handle, 1 EndHandle |
| ParameterizedLocation | `segmentIndex` Int32, `value` Double | | |
| PointD | `x`, `y` Double | | |
| GeneralMatrix (ISerializable) | `m` Int32, `n` Int32, `a` | SystemClass `System.Double[][]` | jagged BinaryArray (element PrimitiveArray Double) of `m` ArraySinglePrimitive Double rows |

`Handle.time` is NonSerialized.

### SessionSettings (fields) and its dictionaries

| member | declared | notes |
|---|---|---|
| `speedSmoothingInterval` | Class `QR.Interval` | `start`, `end` Double |
| `smoothingIntervals` | SystemClass `SCG.Dictionary`2[<WaypointAttribute>,<Interval>]` | may be null in old files (getter recreates defaults) |
| `routeLineSettingsCollection` | SystemClass `SCG.Dictionary`2[<WaypointAttribute>,<RouteLineSettings>]` | |
| `markerDrawers` | SystemClass `SCG.Dictionary`2[<MarkerType>,<IMarkerDrawer>]` | values CircleDrawer / DiscAndCircleDrawer / DiscDrawer |
| `circleTimeRadius` | Primitive Double | 0 in old files → set to 45 on load |

Dictionary`2 (ISerializable, system class):

| member | declared | value |
|---|---|---|
| `Version` | Int32 | modification count (any) |
| `Comparer` | SystemClass `SCG.ObjectEqualityComparer`1<K>` | memberless; shared between dictionaries with the same key type. CLR 4 writes `EnumEqualityComparer`1` — do **not** use it |
| `HashSize` | Int32 | bucket count (a prime ≥ count; 7 in the files; `dictionaryHashSize()`) — must be > 0 when there are entries |
| `KeyValuePairs` | SystemClass `SCG.KeyValuePair`2[<K>,<V>][]` | BinaryArray of inline `KeyValuePair`2` objects `{key, value}`; key = inline enum, value declared Class (type of first value). Member omitted when the dictionary is empty |

Keys: `QR.WaypointAttribute` (Pace 0, HeartRate 1, Altitude 2, Speed 3, DirectionDeviationToNextLap 4, ElapsedTime 5,
Distance 6, Inclination 7, Direction 8, Longitude 9, Latitude 10, PixelX 11, PixelY 12, MapReadingState 13,
MapReadingDuration 14, PreviousMapReadingEnd 15, NextMapReadingStart 16); `QR.MarkerType` (Start 0, Lap 1, Stop 2,
MouseHover 3, Handle 4, ActiveHandle 5, MovingActiveHandle 6). Entry order = insertion order (keep it).
All test files contain 6 attribute entries per dictionary (Pace, HeartRate, Altitude, Speed,
DirectionDeviationToNextLap, MapReadingDuration) and 7 marker drawers.
**Sharing:** in all test files `Session.settings` is the *same object* as `DocumentSettings.defaultSessionSettings`
(one SessionSettings instance per file) — preserve this identity when mapping. `Document.UpdateDocumentToCurrentVersion` adds missing Speed / DirectionDeviationToNextLap /
MapReadingDuration entries after loading.

### Settings value classes

| class | kind | members (declared) |
|---|---|---|
| RouteLineSettings | ISerializable | `colorRange` Class ColorRange, `width` Double, `maskColor` Int32 (ARGB), `maskWidth` Double, `maskVisible` Boolean, `alphaAdjustment` Double, `monochromeWidth` Double, `monochromeColor` Int32 (ARGB). Old files: only the first 6 (reader checks `MemberCount > 6`; missing → monochromeColor = ARGB(160, Red), monochromeWidth = 3; UpdateDocumentToCurrentVersion only replaces a transparent-black monochromeColor) |
| ColorRange | ISerializable | `gradient` Class Gradient, `startValue` Double, `endValue` Double |
| Gradient | ISerializable | `colors` PrimitiveArray Int32 (ARGB per stop), `locations` PrimitiveArray Double, `name` String |
| CircleDrawer | ISerializable | `color` Int32, `radius` Double, `lineWidth` Double |
| DiscDrawer | ISerializable | `color` Int32, `radius` Double |
| DiscAndCircleDrawer | ISerializable | `innerColor` Int32, `innerRadius` Double, `outerColor` Int32, `outerRadius` Double, `outerLineWidth` Double |
| ColorRangeIntervalSliderSettings | fields | `minValue`, `maxValue` Double |
| LapHistogramSettings | fields | `binWidth` Double |
| Interval | fields | `start`, `end` Double |

### How common .NET shapes appear

| shape | representation | helper |
|---|---|---|
| `List<T>` | system object `{_items: T[] (capacity, null-padded), _size: Int32, _version: Int32}`; `_items` declared Class `QR.T[]` (BinaryArray, element Class) | `listItems`, `makeList` |
| `Dictionary<K,V>` | see above | `dictionaryEntries`, `makeDictionary` |
| `T?` field | declared `System.Nullable`1[…]` or `System.X` (first instance); value = boxed T or null | `getNullableDouble`, `unwrapNullable` |
| enum | inline object of the enum class with one member `value__` (Int32) | `getEnum`, `makeEnum` |
| `Color` | QuickRoute stores colours as `Int32` ARGB (`Color.ToArgb()`), never as `System.Drawing.Color`. (A raw Color struct would be `{name String, value Int64, knownColor Int16, state Int16}`, state 1 = known colour, 2 = ARGB — supported by `colorFromValue`) | `fr::colorFromArgbInt` |
| `Bitmap` | `System.Drawing.Bitmap {Data: byte[] PNG}` (only in `Map.image`) | `bitmapData`, `makeBitmap` |
| `DateTime` | primitive 64-bit `dateData` (ticks \| kind<<62) | `toDateTime()` |
| `double[][]` | jagged BinaryArray | `Array` |

---------------------------------------------------------------------------------------------------

## 4. QuickRoute-exported JPEG (QuickRouteJpegExtensionData)

### Segment layout (as written by ImageExporter + GDI+)

```
FF D8                      SOI
FF E0 len "JFIF\0" ...     JFIF APP0 (GDI+)
FF E0 len "QuickRoute" ... one or more APP0 segments, payload = "QuickRoute" + chunk (≤ 65523 data bytes)
FF E1 len "Exif\0\0" MM... EXIF (GDI+, big-endian TIFF)
FF DB ... FF C0 ... FF C4 ... FF DA ...  image data
```

* Identifier: ASCII `QuickRoute` (10 bytes, no terminator), marker APP0 (`0xE0`).
* `FromStream` reader quirk: walks markers from SOI, accepts only APP0 segments; it does **not** skip non-APP0
  segments, so the QuickRoute segments must come right after SOI / leading APP0s (before EXIF).
  `fr::io::extractQuickRouteJpegData` reproduces this exactly; `JpegSegments::appData(0, "QuickRoute")` is the
  generic equivalent.
* `EmbedDataInImage`: requires SOI + APP0 at the start; copies SOI + first APP0, writes the new chunks, then copies
  remaining APP0s except old QuickRoute ones and everything from the first non-APP0 marker on.
  Port: `fr::io::embedQuickRouteJpegData` (byte-identical on the test files).
* `Document.OpenFromJpeg` also reads EXIF 0x5010 (JPEG quality, default 80) to re-encode the cropped map.

### Payload codec (little-endian `BinaryWriter`)

Top level = sequence of `tag:uint8, length:uint32, data[length]`; unknown tags are skipped.

| tag | name | data |
|---|---|---|
| 1 | Version | 4 bytes `1,0,0,0` → "1.0.0.0" |
| 3 | ImageCornerPositions | 4 × LongLat (written before tag 2) |
| 2 | MapCornerPositions | 4 × LongLat |
| 4 | MapLocationAndSizeInPixels | uint16 x, y, width, height (map rectangle inside the exported image) |
| 5 | Sessions | uint32 count, then per session `tag 6, uint32 length, session data` |

LongLat = int32 longitude·3 600 000, int32 latitude·3 600 000 (`Convert.ToInt32` = banker's rounding).
Corner order: (left,bottom), (left,top), (right,top), (right,bottom) of the image/map in map pixel space.

Session data = sequence of tagged records:

| tag | name | data |
|---|---|---|
| 7 | Route | uint16 attribute flags (1 Position, 2 Time, 4 HeartRate, 8 Altitude), uint16 extra bytes per waypoint (0), uint32 segment count; per segment uint32 waypoint count; per waypoint LongLat, Time, [uint8 HR clamped 0–255], [int16 altitude clamped] |
| 8 | Handles | uint32 count; per handle 9 doubles (matrix diag(p,p,1)·T, row-major), uint32 segmentIndex, double value, double x·p, double y·p, int16 type (p = PercentualSize) |
| 9 | ProjectionOrigin | LongLat |
| 10 | Laps | uint32 count; per lap int64 `ToUniversalTime().ToBinary()`, uint8 LapType |
| 11 | SessionInfo | string name, string club, uint32 id, string description (string = uint16 byte length + UTF-8, ≤ 65535) |
| 12 | MapReadingInfo | optional; sequence of Time values until the record ends |

Time = uint8 type; 0 Full → int64 `ToUniversalTime().ToBinary()`; 1 Delta → uint16 milliseconds since the previous
time. Writer: delta when `(t − last).Ticks / 10000 ≤ 65535`, `last` restarts at `DateTime.MinValue` for every
segment (first waypoint of a segment is Full) and is never advanced for map readings (all Full); a negative
delta would be truncated to uint16 (original bug). Reader: `last` persists across segments; delta → `last.AddSeconds(ms/1000)`.
On read, sessions get `new SessionSettings()`, handles get the default Handle marker drawer, the initial
transformation is the first handle's matrix, map readings are re-inserted with `Route.AddMapReadingWaypoints`.

### EXIF (ImageExporter.SetExifData via ExifWorks / GDI+ property items)

| IFD | tag | type | value |
|---|---|---|---|
| IFD0 | 0x0131 Software | ASCII | `"QuickRoute 2.4"` |
| IFD0 | 0x5010 JPEG quality (GDI+ private) | BYTE | quality % (only for JPEG export) |
| IFD0 | 0x8825 GPS IFD pointer | LONG | |
| GPS | 0x0000 GPSVersionID | **LONG** 0x00000202 (bytes {2,2,0,0} written as UnsignedLong – quirk) | |
| GPS | 0x0001 / 0x0003 LatitudeRef / LongitudeRef | ASCII | "N"/"S", "E"/"W" |
| GPS | 0x0002 / 0x0004 Latitude / Longitude | 3 RATIONAL | (deg,1) (min,1) (sec·10⁶, 10⁶) of the average of the 4 map corners |

GDI+ writes big-endian ("MM") TIFF: IFD0, its data, GPS IFD, its data, plus 2 padding bytes. `fr::io::ExifData`
reproduces this layout (minus the padding) and `setJpegExif` replaces/inserts the APP1 after the leading APP0s.

---------------------------------------------------------------------------------------------------

## 5. Map images

QuickRoute map sources (CreateNewForm): *Image files* (`*.jpg;*.jpeg;*.gif;*.png;*.tif;*.tiff`, any GDI+ format —
BMP also works), *QuickRoute files* (map taken from a `.qrt`), *KMZ* (first root-level `.kml`, first
`GroundOverlay`: `Icon/href` = image entry, `LatLonBox` north/south/east/west/rotation° → Transformation; if the image
carries a QuickRoute JPEG extension, its sessions' average transformation is used instead).
FastRoute adds HEIC/HEIF (libheif, fallback WIC), PDF (rendered on white, default 300 dpi) and WebP. `Map.rawData`
must stay GDI+-readable: `fr::io::loadImage(...).compatibleBytes` is the original file for JPEG/PNG/GIF/BMP/TIFF,
PNG for PDF / lossless / transparent images, JPEG q95 for HEIC and lossy WebP.
