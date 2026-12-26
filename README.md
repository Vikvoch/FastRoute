# FastRoute

FastRoute is a route analysis tool for orienteering on Windows. Put your GPS track on a scanned, photographed or exported
map, adjust it to the map, and analyse pace, heart rate, splits and map reading.

It is a C++20 / Qt 6 rewrite of QuickRoute 2.4 by Mats Troeng and works with the same `.qrt` files and QuickRoute JPEGs.

**[Download](https://github.com/Vikvoch/FastRoute/releases/latest)** ·
**[User guide](docs/USER_GUIDE.md)** ·
**[What's new](CHANGELOG.md)**

## What it adds to QuickRoute

- **Event database:** a folder with your races and trainings. Details, course and result are filled in from ORIS, the
  Czech orienteering system.
- **Upload** of an event with its map and route to your own event database website.
- **Map exchange:** several maps in one event, each with the part of the route run on it.
- **More maps:** HEIC/HEIF phone photos, PDF and WebP.
- **Map editing:** rotate, crop or resize the map after adjusting the route; the route moves along.
- **More routes:** KML/KMZ, IGC, NMEA, Suunto, TrainingPeaks PWX and gzip-compressed files.
- **Compact light interface**, an installer, a portable version and updates from within the app.

Features listed under "Unreleased" in the [changelog](CHANGELOG.md) come with the next version.

Left out on purpose: publishing to DOMA, WinSplits, and reading GPS devices directly.

## Goals

- Keep QuickRoute's behaviour and stay compatible with its files in both directions.
- Make it quick to get from a map and a watch file to an analysed, archived and shared race.
- Stay compact and simple to use.

[docs/FEATURES.md](docs/FEATURES.md) shows what is done, tested and still open.

## Documentation

| Document | For |
|---|---|
| [User guide](docs/USER_GUIDE.md) | using the app |
| [Data formats and network APIs](docs/API.md) | `event.json`, the upload API, ORIS, updates |
| [Features](docs/FEATURES.md) | status of every feature |
| [Code conventions](docs/PORTING.md) | working on the code |
| [`.qrt` and JPEG format](docs/qrt-format.md) | QuickRoute's file formats |
| [Agent instructions](AGENTS.md) | coding agents, changelog and release rules |

## Building (Windows)

Requirements: CMake 3.24 or newer, Ninja, Qt 6.8.3 with the `qtpdf`, `qtimageformats` and `qtpositioning` modules, vcpkg
(`VCPKG_ROOT`, default `C:\vcpkg`), and one of these toolchains:

- **MinGW (no Visual Studio needed):** the Qt `mingw_64` kit and MinGW 13.1 from the Qt installer
  (`Tools\mingw1310_64`).
- **MSVC:** Visual Studio 2022 or its Build Tools (C++ workload) and the Qt `msvc2022_64` kit.

```bat
:: one-time: native dependencies (libheif with the libde265 decoder, miniz)
tools\vcpkg-install.cmd
:: configure and build (default build dir "build", target "all", config Release)
tools\build.cmd
build\FastRoute.exe
:: test
ctest --test-dir build --output-on-failure
```

Qt is expected under `QT_ROOT` (default `%USERPROFILE%\Qt`). The scripts use MinGW if its Qt kit is installed and MSVC
otherwise. Set `FR_TOOLCHAIN=mingw` or `FR_TOOLCHAIN=msvc` to choose, and use a separate build dir for each. Tests that
need personal maps and routes are skipped when `testdata/` is missing.

## Packaging and releases

```bat
:: one-time: Inno Setup 6 and GitHub CLI
winget install JRSoftware.InnoSetup GitHub.cli
gh auth login
:: only build the installer and the portable ZIP into dist\
tools\package.cmd
:: build and publish a release
tools\release.cmd -Version X.Y.Z
```

`release.cmd` sets the version, dates the changelog section, builds both files, commits, tags, pushes and creates the
GitHub release. Try it with `-DryRun` first. The steps before a release, including the update of these documents, are in
[AGENTS.md](AGENTS.md#releases).

The installer ([installer/FastRoute.iss](installer/FastRoute.iss)) installs for the current user or for all users, offers
the app's languages and associates `.qrt` files.

## Layout

| Path | Contents |
|---|---|
| `src/app` | entry point and version |
| `src/core` | data model, adjustment, route drawing, settings, event database, ORIS parsing |
| `src/core/routeproperties` | the analysis values of the split times table |
| `src/core/importers`, `src/core/exporters` | route file importers; image, GPX, KMZ, route data and website exporters |
| `src/io` | `.qrt` reader and writer, QuickRoute JPEG data, EXIF, image loading |
| `src/ui` | main window, map canvas, dialogs, network clients |
| `tests` | Qt Test programs, one per file |
| `resources` | icons, cursors, translations |
| `tools`, `installer` | build, packaging and release scripts; Inno Setup script |
| `licenses` | third-party licenses shipped with the app |

## License

FastRoute has no license of its own yet. It re-implements QuickRoute's behaviour and file formats and reuses its icons
and translated texts. The [QuickRoute repository](https://github.com/matstroeng/quickroute) does not contain a license file,
so its terms still have to be clarified before FastRoute can get one.

Third-party licenses are in [licenses/](licenses/) and are installed with the app. libheif is built without its x265
(GPL) encoder.
