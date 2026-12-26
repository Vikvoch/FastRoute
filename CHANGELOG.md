# Changelog

User-visible changes to FastRoute. Newest first. Each release section becomes the GitHub release
notes and the "what's new" text in the app's update dialog, so write for users, not developers.
Maintained by the coding agents (see AGENTS.md); `tools\release.cmd` turns [Unreleased] into a version.

## [Unreleased]

## [0.3.0] - 2026-12-26

- New: Czech translation.
- New: help button with the user guide (F1), what's new, reporting a problem, updates and About, which tells more about FastRoute.
- New: change the map image or the route file of the open document in Edit event. The Event information window is gone; Edit event shows the same.
- Edit event creates the event's details only if you fill in any, not when you just change the map or the route.
- FastRoute looks for a new version every time it starts and shows a window when there is one.
- Moving the map is reworked: it follows the mouse smoothly and is no longer let go or jumps when another button or the wheel is touched.
- Hold the mouse wheel down to move the map, like with the right button. It no longer moves the route.
- Zooming keeps the place under the mouse cursor where it is, instead of the middle of the map.
- The route is easier to see: its colors are less transparent and it gets thinner more slowly than the map when you zoom out. Colors and opacity you picked yourself do not change.
- The blue handles of the Adjust route tool have a white rim and stay visible when you zoom out, so they are easier to see and grab.
- New icons for the settings and the Adjust route tool.
- Full screen is removed.
- New: the New document window looks like Add event. Drop the map and the route on it, or select both at once with either Browse button.
- New: rotate, crop or resize the map of the open document from the toolbar. The adjusted route moves along, and it can be undone.
- The window for turning and cropping a map opens in the shape of the map and shows all of it. Zoom in with the mouse wheel.
- Fixed: resizing a map after turning it no longer cuts off a part of it.
- A new document without an event is first saved in the folder of its map image.
- Fixed: a route file can be dropped on the New document window.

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

