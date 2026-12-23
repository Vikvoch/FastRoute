# FastRoute feature checklist

Parity target: QuickRoute 2.4 (Windows/.NET). FastRoute keeps every feature except online publishing
(Publish map to DOMA, WinSplits integration), direct GPS device reading (Garmin USB, GlobalSat, JJ-Connect —
import the device's exported files instead) and the update check / donate button.

Ticked items are covered by automated tests (unit tests + `tests/test_ui_smoke.cpp`, which drives
the real main window). Unticked items are implemented but not yet verified end to end.

## Documents
- [x] New document from map + route (Create New wizard: map file, route file or GPS device, sessions, time offset)
- [x] Open `.qrt` (QuickRoute binary documents, all versions), QuickRoute-exported `.jpg` (embedded route data), QuickRoute 1.0 `.xml`
- [ ] Save / Save as `.qrt` (readable by original QuickRoute) and as QuickRoute JPEG
- [ ] Recent documents list, "save changes?" prompt, drag & drop of files onto the window, open from command line
- [ ] Multiple sessions per document: import routes (Import routes…), session list with visibility checkboxes, per-session settings
- [x] Undo / redo of all editing actions

## Event database
- [x] NEW: Add event: map + route file (all route formats), details from ORIS, event folder with `event.json` in the database folder
- [x] NEW: Edit event / Event information buttons; for a document without an `event.json`, Edit creates it next to the `.qrt`
- [x] NEW: Map images and route files dropped on the main window start Add event

## Map sources
- [x] Images: jpg/jpeg, gif, png, tif/tiff, bmp (original) + webp
- [ ] Map taken from an existing `.qrt` or QuickRoute `.jpg`
- [ ] KMZ ground-overlay maps (map + georeference)
- [x] NEW: HEIC / HEIF (phone photos of maps)
- [x] NEW: PDF (page + resolution selection)
- [ ] Map from URL
- [ ] Map rotation / image manipulation (Image manipulator dialog)

## Route sources
- [x] GPX 1.0 / 1.1 (tracks, routes, waypoints; heart rate via Garmin TrackPointExtension)
- [x] Garmin TCX, Garmin FIT
- [ ] FRWD txt, Navilock .act, Polar HRM, Polar ProTrainer, Garmin ANT Agent history
- [x] NEW: KML/KMZ tracks, IGC, NMEA, Suunto SML, TrainingPeaks PWX, gzip-compressed variants (*.gpx.gz, *.fit.gz, …)
- [ ] Session/lap selection when a file/device contains several activities

## Route adjustment (canvas)
- [ ] Tools: pointer, adjust route (handles: add, move, delete, rotate/scale between handles), zoom in/out, crop route (cut before/after), add split time (lap)
- [ ] Zoom combo + mouse wheel, pan, full screen (F11), show/hide right and bottom panels
- [x] Route line rendering: simple monochrome and extended color-coded (gradient by attribute) with mask/edge, transparency, secondary color coding (split line)
- [ ] Markers: handles, laps, start/stop, circle time radius, map reading indicators
- [ ] Momentaneous info panel following the mouse (selectable properties), dynamic help text

## Analysis
- [ ] Color coding by pace, speed, heart rate, altitude, direction deviation, map reading duration, inclination
- [ ] Color range interval slider + editor, auto-adjust color range, gradient editor, line width, edge width/color, smoothing interval, circle time radius
- [ ] Split times grid with selectable route property columns (≈80 properties: pace, speed, HR, distance, straight-line, ascent/descent, circle times, map reading stats…), sorting, copy to clipboard, print, delete
- [x] Change start time (time offset), edit/add/delete laps (LapTimeForm), insert idle time
- [x] Line graph of an attribute vs time/distance with hover sync to the map
- [x] Lap histogram (bin width, export image)

## Export
- [x] Image (JPEG with embedded QuickRoute data, PNG, TIFF; size/quality selector)
- [x] KMZ (map as ground overlay, route as colored line, replay/tail options) — Open in Google Earth writes a temp KMZ and opens it
- [ ] Open multiple QuickRoute files in Google Earth (multi-file KMZ)
- [x] GPX export
- [x] Route data export (XML / CSV with selectable attributes and sampling interval)

## Settings
- [ ] Application settings dialog, language selection (8 original translations), persistent settings
