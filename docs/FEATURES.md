# FastRoute feature checklist

The baseline is QuickRoute 2.4. "NEW" marks what FastRoute adds.

- `[x]`: covered by an automated test.
- `[ ]`: implemented, but not (or only partly) covered by a test, unless the line says otherwise.

Left out on purpose: online publishing (DOMA, WinSplits), reading GPS devices directly (import the device's
exported files instead), the donate button, full screen.

## Documents
- [x] New document from map + route (New document window: map file, route file, person); NEW: both files dropped or selected at once, first save next to the map
- [x] Open `.qrt` (QuickRoute binary documents, all versions), QuickRoute-exported `.jpg` (embedded route data)
- [ ] Open QuickRoute 1.0 `.xml`: only with the "QuickRoute 1.0 xml files" filter in the Open window; not recognized otherwise, as in QuickRoute 2.4
- [x] Save / Save as `.qrt`; the saved file and an exported QuickRoute JPEG open again
- [x] Saved `.qrt` files open in the original QuickRoute (no automated test)
- [ ] Recent documents list, "save changes?" prompt, dropping a document on the window, open from command line
- [ ] Multiple sessions per document: session list with visibility checkboxes, per-session settings
- [ ] Import routes into an open document: NOT AVAILABLE. The window (`AddSessionsForm`) exists, but its command is hidden, as in QuickRoute 2.4
- [x] Undo of cropping and adding a split time, undo / redo of map changes
- [ ] Undo / redo of the other editing actions (handles, start time, moving and deleting split times)

## Event database
- [x] NEW: Add event: map + route file (all route formats), details from ORIS, event folder with `event.json` in the database folder
- [x] NEW: Edit event shows and changes the details; for a document without an `event.json` it creates one next to the `.qrt`, if any details are filled in
- [x] NEW: Change the map image or the route file in Edit event, also in the event's folder
- [x] NEW: course and result from ORIS (by registration number, compared locally), type, sport, night, map scale, results link (filled in with the splits page of the class in ORIS) (`event.json` version 2)
- [x] NEW: Upload to the event database website: map in three sizes, GPX, adjusted route, position (`DatabaseExporter`, `DatabaseClient`)
- [x] NEW: Several maps of one event after a map exchange (`event.json` version 3): added at once, each open in its own window (`/map <document>`), linked later in Edit event, uploaded together with their cut routes
- [x] NEW: Map images and route files dropped on the main window start Add event

## Map sources
- [x] Images: jpg/jpeg, png, tif/tiff, bmp (original) + webp
- [ ] Images: gif
- [ ] Map taken from an existing `.qrt` or QuickRoute `.jpg`
- [ ] KMZ ground-overlay maps (map + georeference)
- [x] NEW: HEIC / HEIF (phone photos of maps)
- [x] NEW: PDF (page + resolution selection)
- [ ] Map from URL
- [x] Map rotation / image manipulation (Image manipulator dialog)
- [x] NEW: Rotate, crop or resize the map of the open document; routes and handles move along, with undo
- [ ] NEW: Direct scanner connection support

## Route sources
- [x] GPX 1.0 / 1.1 (tracks, routes, waypoints; heart rate via Garmin TrackPointExtension)
- [x] Garmin TCX, Garmin FIT
- [x] FRWD txt, Navilock .act, Polar `.hrm` file next to a GPX file
- [x] NEW: KML/KMZ tracks, IGC, NMEA, Suunto SML, TrainingPeaks PWX, gzip-compressed variants (*.gpx.gz, *.fit.gz, …)
- [ ] Session/lap selection when a file/device contains several activities

## Route adjustment (canvas)
- [x] Tools: pointer, adjust route (add, move and delete handles), crop route (before/after), add split time
- [x] Zoom and pan; NEW: moving the map with the right button or the wheel held down, in step with the display
- [x] NEW: zooming at the mouse cursor
- [ ] Zoom box, mouse wheel, show/hide right and bottom panels
- [x] Route line rendering: simple monochrome and extended color-coded (gradient by attribute) with mask/edge, transparency, secondary color coding (split line)
- [x] NEW: less transparent default line colors; the route line and the handles stay visible when the map is zoomed out
- [ ] Markers: handles, laps, start/stop, circle time radius, map reading indicators
- [ ] Momentaneous info panel following the mouse (selectable properties), dynamic help text

## Analysis
- [ ] Color coding by pace, speed, heart rate, altitude, direction deviation, map reading duration
- [ ] Color range interval slider + editor, auto-adjust color range, gradient editor, line width, edge width/color, smoothing interval, circle time radius
- [ ] Split times grid with selectable route property columns (≈80 properties: pace, speed, HR, distance, straight-line, ascent/descent, circle times, map reading stats…), sorting, copy to clipboard, print, delete
- [x] Add split times
- [ ] Change start time (time offset), move and delete split times, type the time of a split (LapTimeForm)
- [ ] Insert idle time: used only by the multi-file KMZ export, there is no command for it
- [x] Line graph of an attribute vs time/distance
- [ ] Hover sync between the line graph and the map
- [x] Lap histogram (bin width)
- [ ] Export of the histogram image: NOT AVAILABLE. The code exists, but its button is always hidden

## Export
- [x] Image (JPEG with embedded QuickRoute data, PNG, TIFF; size/quality selector)
- [x] KMZ (map as ground overlay, route as colored line, replay/tail options)
- [ ] Open in Google Earth (writes a temp KMZ and opens it)
- [ ] Open multiple QuickRoute files in Google Earth (multi-file KMZ)
- [x] GPX export
- [x] Route data export (XML with selectable attributes and sampling interval)

## Settings
- [x] Persistent settings, loading of translations
- [ ] Language selection (English and 9 translations; Czech is NEW)
- [x] NEW: Event database settings (folder, registration number, website); the upload token is encrypted

## Installation and updates
- [ ] NEW: Installer (current user or all users) and portable ZIP
- [x] NEW: Update check: reading the release and comparing versions
- [x] NEW: Update window at every start if there is a new version, unless it is skipped
- [x] NEW: Help menu
- [ ] NEW: Downloading and running the update
