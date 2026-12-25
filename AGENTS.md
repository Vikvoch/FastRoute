# Instructions for coding agents

FastRoute is a C++20 / Qt 6 rewrite of QuickRoute 2.4 (orienteering route analysis) for Windows.
It must keep QuickRoute's behaviour and stay compatible with its `.qrt` files and QuickRoute JPEGs.

## Where things are
- `README.md`: overview, goals, building, layout
- `docs/USER_GUIDE.md`: how to use the app, for users
- `docs/API.md`: `event.json`, the upload API, ORIS and update requests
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

## Documentation (required before every release)
Bring the docs up to date as part of every release, without being asked. Go through the `[Unreleased]` entries and
`git diff <last tag>..HEAD`, and check each document against the code, not against memory:
- `docs/USER_GUIDE.md`: new or changed features, button names, shortcuts, file formats, messages, what is sent
  over the internet. Write for orienteers: what to press and what happens, no code or class names.
- `docs/API.md`: any change to `event.json`, requests, limits, retries, settings or `FR_*` variables. The upload API
  must match the website's `docs/api.md`; tell the user if they differ.
- `docs/FEATURES.md`: add new features; tick only what a test covers.
- `README.md`: feature list, goals, requirements, layout.
- `docs/PORTING.md`, `docs/qrt-format.md`: only if conventions or the format changed.

Remove what is no longer true. Check that links and named files exist. Do not put personal data, tokens or private
addresses in the docs: the repository is public. If nothing needs changing, say so in the release summary.

## Releases
Only when the user asks for a release:
1. Update the documentation as above and commit it as "Update documentation for X.Y.Z". The request for a release
   covers this commit. Ask before committing any other uncommitted changes.
2. Run the tests.
3. Run the release script:

       tools\release.cmd -Version X.Y.Z      # add -DryRun to build without publishing, -Draft for a draft release

It checks the tree is clean and `[Unreleased]` has entries, bumps `project(VERSION)`, dates the
changelog section, builds the installer and portable ZIP, commits "Release X.Y.Z", tags `vX.Y.Z`,
pushes, and creates the GitHub release with both files. Version numbers: patch for fixes only,
minor for new features. The in-app updater finds the asset ending `-windows-Setup.exe`; keep that name.

## Git
Commit only when the user asks. Do not commit `testdata/` or `Test_data/` (personal files).
