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

Qt is expected under `QT_ROOT` (default `%USERPROFILE%\Qt`). CMake and Ninja are taken from its
`Tools` folder when they are not on the PATH. Run the tests with
`ctest --test-dir build --output-on-failure`.

## Packaging and releases (Windows)

```bat
:: one-time: Inno Setup 6
winget install JRSoftware.InnoSetup
:: build (Release, build-mingw), stage dist\FastRoute, build the installer and the portable ZIP
tools\package.cmd
```

This produces `dist\FastRoute-<version>-windows-Setup.exe` and `dist\FastRoute-<version>-windows-portable.zip`.
The version is `project(VERSION)` in `CMakeLists.txt`.

* The installer ([installer/FastRoute.iss](installer/FastRoute.iss)) asks whether to install for the current
  user (no administrator rights) or for all users. It offers the app's languages and stores the chosen one
  as the app's initial language. It also associates `.qrt` files and adds a Start menu shortcut and an
  uninstaller.
* The portable ZIP is the staged folder (`cmake --install`): unzip and run `FastRoute.exe`.

**Releasing:** bump `project(VERSION)`, run `tools\package.cmd`, then publish both files as a GitHub release
tagged `v<version>`:

```bat
gh release create v1.1.0 dist\FastRoute-1.1.0-windows-Setup.exe dist\FastRoute-1.1.0-windows-portable.zip --notes "..."
```

**Updates:** FastRoute checks the latest GitHub release of `Vikvoch/FastRoute` at startup (at most once a
day, setting `CheckForUpdates`) and from *Check for updates* in the settings menu. When a newer version is
available, it shows the release notes. An installed copy can then download the installer, run it silently
and restart. A portable copy opens the release page instead. The check only works once the repository is
public. To test it, set `FR_UPDATE_URL` to a local copy of the release JSON.

Third-party license texts are in [licenses/](licenses/) and are installed with the application. libheif
is built without its x265 (GPL) encoder, so `vcpkg.json` leaves out the `hevc` feature.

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
| `tools` | Build, packaging and resource-generation scripts |
| `installer` | Inno Setup script and the Lithuanian installer translation |
| `licenses` | Third-party license texts shipped with the application |

## License

FastRoute was produced by reverse-engineering QuickRoute 2.4 (decompiling the installed .NET
assemblies) and re-implementing its behaviour, file formats and resources (icons, translated
strings). The original's license status is not stated in the installed binaries. Before
distributing FastRoute, confirm the license of QuickRoute (a Linux/Mono port is packaged by
Debian as `quickroute-gps`) and license FastRoute compatibly. Until then, treat this repository as
private.
