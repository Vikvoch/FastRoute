# Data formats and network APIs

For developers: the event database on disk, and every network request FastRoute makes. The `.qrt` format is in
[qrt-format.md](qrt-format.md).

FastRoute offers no API of its own. It is a client of three services:

| Service | Purpose | Code |
|---|---|---|
| Event database website | upload events | `core/exporters/DatabaseExporter`, `ui/DatabaseClient` |
| ORIS | event details and results | `core/OrisEvents` (parsing, matching), `ui/OrisClient` (requests) |
| GitHub Releases | updates | `core/UpdateInfo`, `ui/UpdateChecker` |

All requests carry `User-Agent: FastRoute/<version>`.

## Event folder and `event.json`

The database is a folder with one subfolder per event: `YYYY_MM_DD[-N] level place`. `N` numbers the events of a day that
has more than one. Code: `core/EventDatabase`, `core/EventDetails`.

`event.json`, format version 2 (example values):

```json
{
  "formatVersion": 2,
  "uuid": "3f2a4c1e-8d0b-4c55-9a53-0f6a2f1b7c10",
  "date": "2026-10-24",
  "startTime": "2026-10-24T10:35:38+02:00",
  "startPosition": { "lat": 50.01, "lon": 15.01 },
  "name": "Oblastní žebříček",
  "location": "Example forest",
  "level": "OŽ",
  "discipline": "MD",
  "organiser": "Example club",
  "region": "Východočeská",
  "mapName": "Example forest",
  "category": "H21",
  "mapFile": "Example forest H21.jpg",
  "routeFile": "Morning_Run.fit",
  "orisId": "1234",
  "parentOrisId": null,
  "type": "race",
  "sport": "OB",
  "night": false,
  "course": { "lengthKm": 5.6, "climbM": 240, "controls": 18 },
  "result": { "place": 7, "starters": 31, "timeS": 3012, "lossS": 245, "status": "" },
  "mapScale": 10000,
  "contourInterval": 5,
  "resultsUrl": "https://example.com/results"
}
```

- Unknown values are `null` or an empty string. `course` and `result` are `null` when nothing in them is known.
- `uuid` identifies the event on the website and must not change. Files of version 1 have none; it is added before
  the first upload.
- `type` is `race` or `training`. `level`, `discipline` and `sport` are ORIS short names, but any text is allowed.
- `result.status` is empty for a classified runner, otherwise the ORIS code, for example `DISK`.
- `maps` exists only after a map exchange, and then `formatVersion` is 3. See below.
- Version 1 lacks `uuid` and everything from `type` on. When reading it, `type` and `night` are derived from the level
  and discipline.
- Saving keeps fields that FastRoute does not know. Other programs may add their own.

### Several maps

After a map exchange, the event has one document per map. The user cuts the route in each to the part run on it:

```json
"maps": [
  { "document": "Example forest H21.qrt", "mapFile": "Example forest H21.jpg" },
  { "document": "Example forest H21 2.qrt", "mapFile": "Example forest H21 2.jpg" }
]
```

- There are at most 10 maps. The names are of files in the event's folder.
- `mapFile` is empty for a linked document whose image file is not known. The `mapFile` of the event stays the first map.
- The document of an added image does not exist until the user saves it.

## Upload API

This section describes what FastRoute sends. The website's own `docs/api.md` is the authority on what is accepted.
When the contract changes, change both.

Base address: `<site>/api/v1/uploads`. Every request has `Authorization: Bearer <token>`. The user creates the token
on the website. It can only upload.

| Step | Request | Expected answer |
|---|---|---|
| Test | `GET /check` | `200 {"ok": true}` |
| 1. Announce | `POST /` without the final slash, JSON manifest | `201 {"uploadId": "..."}` |
| 2. Send each file | `PUT /<uploadId>/files/<kind>`, the file as body | `204` |
| 3. Publish | `POST /<uploadId>/commit` | `200 {"eventId": "..."}` |

Nothing changes on the website before step 3. The finished event is at `<site>/events/<uuid>`.

### Manifest

```json
{
  "eventId": "3f2a4c1e-8d0b-4c55-9a53-0f6a2f1b7c10",
  "details": { "date": "2026-10-24", "name": "Oblastní žebříček" },
  "stats": { "distanceM": 8210, "durationS": 3012, "climbM": 240, "avgHr": 168 },
  "georef": {
    "width": 3508, "height": 2480,
    "corners": [[15.00, 50.02], [15.04, 50.02], [15.04, 50.00], [15.00, 50.00]]
  },
  "files": [
    { "kind": "map", "contentType": "image/jpeg", "size": 6915420, "sha256": "<hex>", "name": "Example forest H21.jpg" }
  ],
  "overwriteDetails": false
}
```

- `eventId` is the `uuid` of `event.json`. Uploading the same event again replaces its files and position.
- `details` is the `event.json` object without `maps`. A `resultsUrl` that is not HTTP(S) is sent as `null`.
- `stats` come from the recorded track, so `distanceM` is the distance run and not the course length. `climbM` and
  `avgHr` are `null` without altitude or heart rate.
- `georef` is the size of `map` in pixels, and `[longitude, latitude]` of its corners: top left, top right, bottom right,
  bottom left. It is computed from the route adjustment.
- `overwriteDetails` is the checkbox in the upload window. When `false`, details edited on the website are kept.

For an event with several maps, `georef` is of the first one. The others are in `extraMaps`, and their files have `map`, which
counts from 1:

```json
"extraMaps": [{ "georef": { "width": 3508, "height": 2480, "corners": ["..."] } }],
"files": [{ "kind": "map", "map": 1, "contentType": "image/jpeg", "size": 6915420, "sha256": "<hex>", "name": "Example forest H21 2.jpg" }]
```

These files are sent to `/files/<kind>?map=1`. An extra map has `map`, `display` and `route`. With one map, neither `extraMaps` nor
`map` is sent.

### Files

| `kind` | Type | Content |
|---|---|---|
| `map` | JPEG, PNG or WebP | full resolution. The original file if a browser shows it exactly like FastRoute and it is at most 80 MB, otherwise JPEG quality 93 |
| `display` | WebP (JPEG if WebP is not available) | at most 4096 px on the longest side |
| `thumb` | WebP (JPEG if WebP is not available) | at most 480 px on the longest side |
| `gpx` | `application/gpx+xml` | the recorded track |
| `route` | `application/json` | the adjusted route on the map |

`route`:

```json
{
  "version": 1,
  "startTime": "2026-10-24T08:35:38Z",
  "segments": [
    { "t": [0, 1], "x": [812.5, 815.1], "y": [1204, 1201.8], "speed": [2.9, 3.1], "hr": [121, 122], "alt": [512, 512] }
  ],
  "laps": [184, 402.5]
}
```

The arrays of a segment have one entry per point. `t` and `laps` are seconds from `startTime`, `x` and `y` are pixels of
`map`, `speed` is in m/s and `alt` in metres. `hr` and `alt` are left out if the route has none; single missing
values are `null`. `laps` are the split times without start and finish.

Only the route selected in the document is uploaded, as it is on the screen, even if the document is not saved. The other
maps of the event are read from their saved documents, first route.

Several maps are sent in the order they were run, which follows from where their routes were cut. A map ends where the next one
begins; if only the earlier one was cut, the next begins at that cut. Two maps with the same uncut route stop the upload.
`startTime` is the same for all. `stats` and `gpx` are of all the parts together. Up to a minute missing between two parts is
joined by a straight line.

### Errors

The website answers `{"error": "<code>", "details": ...}`.

- A broken connection and the statuses 422, 429 and 5xx (except 507) are tried up to three times, with growing
  pauses. 422 means that the file was damaged on the way.
- `unauthorized` and `storage_full` have their own messages. Other codes are shown with their `details`.
- An error without a code is reported as "no event database at this address".
- A request is given up after 60 seconds without any data.

### Security

- The token is only sent over HTTPS, or HTTP to this computer (for testing).
- Redirects are not followed, so the token cannot end up at another site.
- In `settings.json` the token is encrypted with the Windows user's key (DPAPI, `core/SecretText`).

## ORIS

[ORIS](https://oris.ceskyorientak.cz/API) is the Czech orienteering information system. FastRoute only reads from it, without
an account: `GET https://oris.ceskyorientak.cz/API/?format=json&method=...`

| Method | Parameters | Used for |
|---|---|---|
| `getEventList` | `all=1`, `datefrom` and `dateto` (the day of the route) | events of that day |
| `getEvent` | `id` | map, start time, classes, courses; the position of multi-day events |
| `getEventResults` | `eventid` | the runner's result |

Matching is done locally. Events are sorted by distance to the start of the route, and the nearest within 10 km is
selected. For several races at the same place, the last one that started before the route did wins. The runner is found
in the results by registration number, which is never sent.

Requests time out after 15 seconds. If ORIS cannot be reached, the event can be filled in by hand.

## Updates

FastRoute reads the latest release of `Vikvoch/FastRoute` from the GitHub API at every start (`checkForUpdates` in
`settings.json`) or on request.

- The tag `vX.Y.Z` is the version, and the release notes are shown in the update window.
- The installer is the asset whose name ends in `-windows-Setup.exe`. Do not rename it.
- Drafts are ignored.
- A window opened for another map of an event (`/map <document>`) does not check at its start.

## Testing without the real services

| Variable | Effect |
|---|---|
| `FR_ORIS_URL` | replaces the ORIS API address |
| `FR_UPDATE_URL` | replaces the address of the release JSON |
| `FR_ORIS_LIVE` (any value) | `test_ui_addevent` also asks the real ORIS |
| `FR_DATABASE_LIVE=<token>`, `FR_DATABASE_ADDRESS` | `test_ui_upload` uploads a real event (default `http://localhost:8787`) |

The live tests need local test data. Otherwise the tests use local servers and never contact the real ones.
