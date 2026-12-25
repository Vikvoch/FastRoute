# Changelog

User-visible changes to FastRoute. Newest first. Each release section becomes the GitHub release
notes and the "what's new" text in the app's update dialog, so write for users, not developers.
Maintained by the coding agents (see AGENTS.md); `tools\release.cmd` turns [Unreleased] into a version.

## [Unreleased]

## [0.2.0] - 2026-12-25

- New: upload the open event with its map and route to your event database website from the toolbar.
- New: map exchange. Add all the maps of an event at once; each opens in its own window, where you cut the route to the part run on it. Link more maps later in Edit event. They are uploaded as one event from any of the windows.
- Fixed: tools and buttons no longer disappear from the toolbar in a narrow window.
- New: events also store the type (race or training), sport, night, course, result, map scale and a link to the results; the course, your result and the link to the splits of your class are filled in from ORIS.
- New: choose the event level and the discipline from the ORIS lists.
- New: event database settings: the folder, your registration number and the website.

## [0.1.0] - 2026-12-23

- New: event database. Add an event from a map and a route file in any supported format; the event details are filled in from ORIS.
- New: see and edit the event details of the open file from the toolbar. If the file has no event yet, editing creates one next to it.
- New: drop a map image or a route file on the main window to add an event.

## [0.0.1] - 2026-12-02

- First release of FastRoute, a rewrite of QuickRoute 2.4 for current Windows.
- Opens and saves QuickRoute `.qrt` documents and QuickRoute JPEG files.
- Imports routes from GPX, TCX, FIT and the other formats QuickRoute reads.
- New: maps from HEIC/HEIF phone photos, PDF pages and WebP images.
- New look: light theme, compact layout, split times with units.
- Windows installer (per-user or all users) and a portable ZIP; checks for updates once a day.

