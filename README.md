# FastRoute

FastRoute is a route-analysis tool for orienteering. It is a modern C++20 / Qt 6 rewrite of
QuickRoute 2.4 (Mats Troeng's .NET application). You draw your GPS track onto a scanned or
exported orienteering map, adjust it to the map, and analyse pace, heart rate, splits and
map-reading behaviour.

FastRoute keeps QuickRoute's feature set and file compatibility, apart from online publishing
(DOMA, WinSplits) and direct GPS device reading. It adds:

* **More map formats**: HEIC/HEIF photos and PDF maps, on top of JPEG/PNG/GIF/TIFF/BMP/KMZ/.qrt.
* **More activity formats**: KML/KMZ, IGC, NMEA, Suunto SML, TrainingPeaks PWX and gzip-compressed
  files, on top of GPX, TCX, FIT and the original device and legacy formats.
* A native, portable C++ code base with no .NET Framework, GDI+ or COM dependencies.

See [docs/FEATURES.md](docs/FEATURES.md) for the full feature checklist.

## Building (Windows)

Requirements: CMake ≥ 3.24, Ninja, Qt 6.8.3 with the `qtpdf`, `qtimageformats` and
`qtpositioning` modules, and one of these toolchains:

* **MinGW (no Visual Studio needed):** the Qt `mingw_64` kit, the MinGW 13.1 toolchain from the
  Qt installer (`Tools\mingw1310_64`), and a standalone vcpkg (`VCPKG_ROOT`, default `C:\vcpkg`).
* **MSVC:** Visual Studio 2022 or its Build Tools (C++ workload) and the Qt `msvc2022_64` kit.

The scripts use MinGW when `<QT_ROOT>\6.8.3\mingw_64` exists and MSVC otherwise. Set
`FR_TOOLCHAIN=mingw` or `FR_TOOLCHAIN=msvc` to choose, and use a separate build dir per toolchain.

```bat
:: one-time: native dependencies (libheif with the libde265 decoder, miniz) via vcpkg manifest mode
tools\vcpkg-install.cmd
:: configure + build (default build dir "build", target "all", config Release)
tools\build.cmd
build\FastRoute.exe
```

Qt is expected under `QT_ROOT` (default `C:\Users\vikto\Qt`). Run the tests with
`ctest --test-dir build --output-on-failure`.

## Layout

| Path | Contents |
|------|----------|
| `src/core` | Data model (Document, Session, Route, laps, handles), adjustment math, settings, rendering of routes |
| `src/core/routeproperties` | The ~80 analysis properties shown in the split-times grid |
| `src/core/importers`, `src/core/exporters` | Activity file importers; KMZ/GPX/image/route-data exporters |
| `src/io` | `.qrt` (.NET BinaryFormatter) reader/writer, QuickRoute JPEG extension data, EXIF, image loading (HEIC/PDF) |
| `src/ui` | Main window, map canvas, dialogs and custom controls |
| `resources` | Icons, cursors, translations (taken from the original application) |
| `docs` | Porting conventions, `.qrt` format notes, feature checklist |
| `tools` | Build and resource-generation scripts |

## License

FastRoute was produced by reverse-engineering QuickRoute 2.4 (decompiling the installed .NET
assemblies) and re-implementing its behaviour, file formats and resources (icons, translated
strings). The original's license status is not stated in the installed binaries. Before
distributing FastRoute, confirm the license of QuickRoute (a Linux/Mono port is packaged by
Debian as `quickroute-gps`) and license FastRoute compatibly. Until then, treat this repository as
private.
