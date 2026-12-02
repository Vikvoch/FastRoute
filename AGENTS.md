# Instructions for coding agents

FastRoute is a C++20 / Qt 6 rewrite of QuickRoute 2.4 (orienteering route analysis) for Windows.
It must keep QuickRoute's behaviour and stay compatible with its `.qrt` files and QuickRoute JPEGs.

## Where things are
- `docs/PORTING.md`: code conventions (naming, namespaces, one class per file, tests)
- `docs/FEATURES.md`: feature checklist; tick an item when a test covers it
- `docs/qrt-format.md`: the `.qrt` file format
- Original QuickRoute C# source, the reference for behaviour: https://github.com/matstroeng/quickroute
  (`QuickRoute.BusinessEntities`, `QuickRoute.UI`, `QuickRoute.Controls`, ...). Read it there
  instead of decompiling the installed QuickRoute.

## Build and test
    tools\build.cmd <build-dir> [target]          # MinGW by default; Release
    ctest --test-dir <build-dir> --output-on-failure
Use your own build directory when several agents work at once. Disk space on C: is tight.

## UI
Compact: small gaps, no hint bubbles, no text menus duplicating buttons, optional panels hidden
behind persisted toggles. Light theme only. User-visible strings must be translatable
(`resources/translations/`).

## Changelog (required)
Every commit that changes something a user can see or notice (feature, fix, behaviour, file
compatibility, installer) adds one line to the `## [Unreleased]` section of `CHANGELOG.md` in the
same commit. Do not add a line for refactoring, tests, build scripts or docs.
- Write for users: what changed for them, not how. One line, present tense, no commit hashes.
  Good: "Split times table shows units." Bad: "Refactor SplitTimesModel::data()".
- Start new features with "New:", fixes with "Fixed:".
- Merge with an existing line when it is about the same thing; never edit released sections.
- The section becomes the GitHub release notes and the app's "what's new" dialog.

## Releases
Only when the user asks for a release:

    tools\release.cmd -Version X.Y.Z      # add -DryRun to build without publishing, -Draft for a draft release

It checks the tree is clean and `[Unreleased]` has entries, bumps `project(VERSION)`, dates the
changelog section, builds the installer and portable ZIP, commits "Release X.Y.Z", tags `vX.Y.Z`,
pushes, and creates the GitHub release with both files. Version numbers: patch for fixes only,
minor for new features. The in-app updater finds the asset ending `-windows-Setup.exe`; keep that name.

## Git
Commit only when the user asks. Do not commit `testdata/` or `Test_data/` (personal files).
