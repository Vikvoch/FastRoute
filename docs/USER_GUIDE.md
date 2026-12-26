# Using FastRoute

FastRoute puts your GPS track on an orienteering map, lets you adjust it to the map, and shows where you
lost time. Download it from the [releases page](https://github.com/Vikvoch/FastRoute/releases).

- [Install](#install)
- [Your first route](#your-first-route)
- [Adjust the route](#adjust-the-route)
- [Split times and cropping](#split-times-and-cropping)
- [Analyse](#analyse)
- [Event database](#event-database)
- [Upload to a website](#upload-to-a-website)
- [Save, export and share](#save-export-and-share)
- [Supported files](#supported-files)
- [Mouse and keyboard](#mouse-and-keyboard)
- [Settings, updates and privacy](#settings-updates-and-privacy)
- [Troubleshooting](#troubleshooting)

## Install

FastRoute runs on 64-bit Windows.

- **Installer** (`...-windows-Setup.exe`): choose between only you (no administrator rights) and all users. It opens
  `.qrt` files in FastRoute and can update itself.
- **Portable** (`...-windows-portable.zip`): unzip it and run `FastRoute.exe`.

## Your first route

You need a map image and a route file from your watch.

1. Press **New** (Ctrl+N).
2. Drop the map image and the route file on the window, or press either **Browse...** button and select both files at
   once (hold Ctrl). You can also choose them one at a time.
   - For a PDF map, also choose the page and the resolution.
   - The **Change** link next to the image size lets you rotate, crop or resize the map.
3. Choose your name, then press **OK**. If the file holds several activities, FastRoute asks which one to use.
4. [Adjust the route](#adjust-the-route) to the map.
5. Press **Save** (Ctrl+S). The `.qrt` file contains the map, the route and your adjustments. The first time,
   FastRoute suggests the folder of the map image.

To keep your races in order with their details and results, start with
[Add event](#event-database) instead of **New**.

Open existing `.qrt` files and JPEG images exported from QuickRoute with **Open** (Ctrl+O), or drop them on the window.
The arrow next to **Open** lists recent files.

## Adjust the route

A new document opens with the **Adjust route** tool selected.

1. Find a place you recognise, for example the start. Drag that point of the route to where it belongs on the map.
   This creates a handle, a blue point with a white rim.
2. Do the same near the finish. The route now has roughly the right position, size and direction.
3. Go through the course and drag the route into place where it is still off, for example at controls and path
   junctions.

Drag a handle to move it again. Ctrl+click deletes it. To add a handle close to an existing one, hold Shift.
Undo with Ctrl+Z.

To turn, crop or shrink the map itself, press **Rotate, crop or resize the map** in the toolbar. Turn it with the
arrows, drag a rectangle over the part to keep, or enter a size in percent, then press **OK**. The window shows the
whole map; zoom in with the mouse wheel and drag with the right button to move around. The adjusted route moves along
with the map. The original image file does not change.

## Split times and cropping

**Add split time** tool:

- Click the route at a control to add a split time.
- Shift+click to type the exact time.
- Drag a split time to move it. Ctrl+click deletes it.

**Crop route** tool: click the route where the race started or ended, check the time, and choose whether to delete the
route before or after that point.

Both tools also work by clicking in the graph below the map.

**Change start time** (the clock button) shifts the whole route in time, for example when the watch had the wrong time.

## Analyse

Select the **Pointer** tool to see the route in colours.

- **Color by** chooses pace, speed, heart rate, altitude, direction deviation or map reading duration. Drag the ends of
  the colour scale, or press **Auto** to fit it to your route. **2nd color** shows another value at the same time.
- **Smoothing** averages the values over a time. **Circle time** is the radius around a control used for the times of
  approaching and leaving it.
- **Split times** lists every leg. Expand a row for details. The columns button shows all columns. Right-click the table
  to choose columns, copy, print or delete a split time.
- **Distribution** shows how your time was spread over the chosen value.
- The **graph** below the map shows the value along the route. Move the mouse over it to see the same place on the map.
- The values at the mouse position are shown in a panel. Right-click it to choose which ones.

The buttons on the right of the toolbar show or hide the right panel and the graph.

## Event database

The event database is an ordinary folder with one subfolder per race or training. FastRoute never needs anything else to
read it, so you can back it up or sync it like any folder.

### Add an event

1. Drop the map image and the route file on the window, or press the arrow next to **New** and choose **Add event**
   (Ctrl+Shift+N).
2. The first time, choose the **Database folder**.
3. FastRoute takes the date and start position from the route and looks for the event in
   [ORIS](https://oris.ceskyorientak.cz), the Czech orienteering system. The nearest event within 10 km is selected.
   Choose another one from the list, or **No ORIS event**, and fill in the rest yourself.
4. Check the details and press **Create**.

A new event needs a level, a location, a map name, and both files. FastRoute copies the files into a new folder and opens
the route. The originals stay where they are. The first **Save** stores the `.qrt` file in the event's folder.

```
2026_11_05 OST Brno - Slatina\
    Slatina NOPB.jpg      the map
    Slatina NOPB.qrt      the FastRoute document, after saving
    Afternoon_Run.gpx     the route file
    event.json            the details
```

When a day has a second event, the folders are numbered: `2026_11_05-1 ...`, `2026_11_05-2 ...`. The first folder is
renamed.

A PDF map uses its first page here. To choose another page, use **New**.

### Your result from ORIS

Enter your registration number in **Settings > Event database**. FastRoute then fills in your place, time and
loss for ORIS events, along with the course and the link to the splits of your class. If the results were not
published yet, open the event later, press **Edit event** and then **Refresh**.

### Details of the open event

**Edit event** shows and changes the details, with links to ORIS and the results. If the open file has no event yet, press
**Save** to create one next to it. Nothing is created if you leave all the details empty.

- The **Browse...** buttons next to the map and the route choose another file for the open document. It changes when you
  press **Save**. In an event's folder the new file is copied there and the old one is kept. Save the document afterwards.
  - A new map of the same shape, such as a better scan, keeps your adjustment. Otherwise adjust the route again.
  - A new route replaces the old one with its laps and adjustment. With several maps, change it in each map's window.

### Map exchange

When you changed maps during the race, the event can have several maps. Each gets its own `.qrt` file in the event's folder.

1. In **Add event**, drop or choose all the map images at once, together with the route. They are numbered by file name.
2. Each map opens in its own FastRoute window with the whole route. In each, adjust the route, cut it with the **Crop route** tool to the
   part you ran on that map, and save.
3. Upload from any of the windows. All the maps are sent as one event.

To add a map later, open **Edit event**, press **Link maps...** and choose images or `.qrt` files you already have. After **Save**, a
linked image opens in a new window; if the event's folder has no route file, FastRoute asks you for it. The list there also opens the
other maps and removes them from the event. Removing a map keeps its files.

## Upload to a website

FastRoute can send an event to an event database website that supports its [upload API](API.md#upload-api).
You need the address of such a website and an account on it. FastRoute does not come with one.

Set it up once in **Settings > Event database**:

1. Enter the address under **Website**. It must start with `https://`.
2. Create a token in the website's settings and paste it under **Upload token**.
3. Press **Test**, then **Save**.

To upload, open the event, adjust its route, and press **Upload to the website**. FastRoute sends the map, the route,
its position on the map, and the event's details. You can upload the same event again after changing it. Details you
edited on the website are kept, unless you tick **Also replace details edited on the website**.

An event with several maps is uploaded as one event. Each map shows the part of the route run on it; distance and time are of
the whole run. The order follows from where you cut the route. Save the maps in the other windows first: only the one you upload from is sent as you see it. FastRoute
warns you if more than a minute of the run is missing between two maps.

If the upload fails or you cancel it, the website keeps what it had before.

## Save, export and share

| What | How | Notes |
|---|---|---|
| FastRoute / QuickRoute document | Ctrl+S | `.qrt`, with everything in it |
| Image | Ctrl+I | JPEG, PNG or TIFF. A JPEG also contains the route and can be opened again as a document. |
| GPX | Ctrl+G | the route for other programs |
| KMZ | Ctrl+K | the map and the route for Google Earth |
| Route data | Ctrl+D | values along the route, as XML |
| Google Earth | Ctrl+E | opens the current document; Ctrl+Shift+E combines several files |

A JPEG you share contains your GPS track and times. Export PNG if you do not want that.

## Supported files

- **Maps:** JPEG, PNG, GIF, TIFF, BMP, WebP, HEIC/HEIF, PDF, and KMZ with a map image.
- **Routes:** GPX, FIT, TCX, KML/KMZ, IGC, NMEA, Suunto SML/XML, TrainingPeaks PWX, FRWD text, Navilock ACT, and
  QuickRoute files. Apart from QuickRoute files, they can be gzip-compressed (`.gpx.gz`).

FastRoute does not read watches directly. Export the activity from the watch's app or website first. The route
needs times.

## Mouse and keyboard

| On the map | |
|---|---|
| Drag with the right button or the wheel held down, or drag an empty place | move the map |
| Drag the route with the left button | adjust it, with the **Adjust route** tool |
| Ctrl + wheel, Ctrl + plus / minus | zoom in and out at the mouse cursor |
| Wheel, Shift + wheel | scroll up and down, sideways |

| Shortcut | |
|---|---|
| Ctrl+N / Ctrl+Shift+N | new document / add event |
| Ctrl+O | open |
| Ctrl+S / Ctrl+Shift+S | save / save as |
| Ctrl+Z / Ctrl+Y | undo / redo |
| Ctrl+I, Ctrl+G, Ctrl+K, Ctrl+D | export image, GPX, KMZ, route data |
| Ctrl+E / Ctrl+Shift+E | Google Earth: this document / several files |
| F1 | this guide |
| Ctrl+Shift+R / Ctrl+Shift+B | show the right panel / the graph |
| Delete | delete the selected split time in the table |

## Settings, updates and privacy

The gear button has the language and the event database. FastRoute is available in Czech, English, Finnish, French,
German, Italian, Lithuanian, Norwegian, Russian and Swedish. A new language applies after a restart.

The question mark button has this guide, the list of changes, a link to report a problem, updates and About.

FastRoute looks for a new version every time it starts and shows a window when there is one. **Skip this version** hides
it until the next one. An installed copy can update itself. A portable copy opens the download page.

What FastRoute sends over the internet:

- **Updates:** a request to GitHub for the latest version.
- **ORIS:** the date of the route and event numbers. Your registration number and position are only compared on your
  computer.
- **Upload:** the map, the GPS track with times, heart rate if recorded, and the event's details, but only to the
  website you entered and only when you press **Upload**.

Settings are stored in `%APPDATA%\FastRoute\settings.json`. The upload token is encrypted for your Windows account, so
it has to be entered again on another computer.

## Troubleshooting

| Problem | What to do |
|---|---|
| "The route file has no route with times" | Export the activity again as FIT, TCX or GPX with times. A planned route has none. |
| The event is not found in ORIS | Check the date. Only events within 10 km of your start are selected automatically; others may be in the list. |
| "You are not in the results of this event in ORIS" | Check your registration number, or try again when the results are published. |
| "Could not rename the folder" | Close the files in that folder and try again. |
| "The website does not accept the token" | Create a new token on the website and enter it in **Settings > Event database**. |
| "There is no event database at this address" | Check the website address. |

Report other problems on [GitHub](https://github.com/Vikvoch/FastRoute/issues).
