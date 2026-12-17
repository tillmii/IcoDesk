# IcoDesk

## Community marketplace

[Create, share and review display modules](marketplace/COMMUNITY.md) with the visual editor.

## Local web interface

Under Design, the web interface follows the case, ring and display accent
colors by default. Switch off "Weboberfläche an IcoDesk anpassen" for the
original dark mint theme. Save to share the preference across browsers.

After Wi-Fi setup, open http://icodesk.local/ or use the IP address on
the WLAN screen. The site is part of the firmware. The hostname changes
if you edit it. Devices on the same network can read the settings over
HTTP. Opening a locked tab displays a large six-digit code on the IcoDesk
and pauses rotation, even when WLAN is hidden. Enter the visible digits
in the six boxes or paste the entire code. The last digit submits the login
automatically. Firmware installation still requires explicit confirmation.
The PIN changes on restart. Successful entry, cancellation or page exit
restores the previous module. If the browser disappears without notifying
the device, the prompt ends after 60 seconds. Turn the encoder to dismiss
it locally. Repeated requests cannot extend the deadline. After a timeout
or cancellation after 15 seconds, automatic display pauses for 15 seconds.
Use **Code erneut anzeigen** in the dialog to request the code again. Use a trusted network and keep
this service off the public internet.
Settings apply directly after saving. Only a hostname change restarts the
device. The configured start module is used at the next boot. The screen
keeps its current module if still enabled. Case and ring colors are stored
on the IcoDesk and included in backups. They only affect the web rendering.
Visible tabs refresh them every ten seconds and when returning to the tab.
On an older device configuration, save once from the browser whose local
colors you want to keep. Older backups preserve the current case colors.
Only the standalone demo simulates the display. The device UI
mirrors the 128 × 160 display and stores a boot-specific session key in
sessionStorage so reloading the tab does not require the PIN again. Locking
clears the key in this tab. Firmware uploads still require the PIN.
The arrows, swipes and taps control the device. Swipe right for the next
module or left for the previous one. Long presses stay local.
The mirror includes the PIN when the WLAN screen is visible. Use it only on a
trusted network because the device serves HTTP. Hidden tabs pause polling.
After the initial HTTP frame, the browser subscribes on port 81 at
`/api/stream`. A one-second heartbeat carries the session key and optional
test colors. The server pushes changed targets and allows two unacknowledged
images per client. A one-byte heartbeat reply contains no pixels.
Image packets begin with the format (0 raw, 1 RLE, 2 XOR against the preceding
target then RLE) and signed direction. RLE uses (count, byte) pairs. The
uncompressed target contains 10,273 bytes including the module index.
The browser draws the slide and shell on the same 250 ms timeline, respecting
reduced motion. The FPS counter measures received device images. Hover over it
to see the transport and timing of the last completed browser transition.
If the socket is unavailable, the browser falls back to HTTP polling
(5–12 Hz, HTTP 204 for unchanged frames) and retries the socket after 15 s.
Live streaming temporarily disables Wi-Fi power saving for lower latency.
The previous setting returns after the stream heartbeat and HTTP activity expire.

Display colors under **Design** are applied in RAM while the unlocked tab
is visible. Undo restores saved colors. Five seconds without a renewal also
restores saved colors. Returning to the tab reapplies pending edits.
Only **Speichern** writes settings to storage.

## Building

Install Node.js 22 and run `npm install` in `frontend` on a fresh checkout.
PlatformIO runs `scripts/embed_web.py` before compilation. It builds the
device UI, gzip-compresses it and generates `src/generated/ConfigPage.h`.
The generated file is ignored by Git. Run `npm run build` inside `frontend`
for a separate offline demo. No filesystem upload is needed.

## Local configuration

The System tab polls `/api/system` every three seconds while visible. The
heap values describe internal heap memory. The low-water mark and largest
free block help distinguish allocation pressure from overall free space.
The firmware percentage refers to the running app slot, not the entire flash.

On the System tab, choose a downloaded JSON file under **Konfiguration
wiederherstellen**. Check the preview and confirm in the unlocked tab to replace
settings. Cancel preserves unsaved edits. WLAN credentials and the PIN are
not imported. Older backups gain missing modules with their defaults.
This restores settings on a working filesystem, not the partition layout.

### One-time migration from the original 4 MiB layout

The default environment and its `icodesk-large` alias use two 1536 KiB OTA
slots and 896 KiB of LittleFS. If System shows 1280 KiB per slot, follow
these steps **before the first upload**. LittleFS moves from 0x290000 to
0x310000. NVS stays in place. Do not erase the entire flash.

1. With the original layout still running, download the active JSON from
   System. Check the file, keep a separate copy and back up any other
   LittleFS files separately. The JSON is not a full filesystem backup.
2. Put the saved settings in `data/config.json` and any other files under
   `data/`. Confirm the entire directory is intended for this device.
3. Before uploading anything, build both images with
   `pio run` and `pio run -t buildfs`.
4. Only when ready to replace the old filesystem, use USB and run
   `pio run -t upload` followed by `pio run -t uploadfs`. Reset the board
   and check settings and partition sizes. For later firmware updates use
   only `pio run -t upload`. Reverting the layout also requires migration.

### Default storage behavior

Flash the firmware normally. No filesystem image is required. Uploading a
filesystem image can overwrite settings. First boot creates `/config.json`
on LittleFS. Only a blank partition is formatted automatically.

The local firmware reads `ConfigManager::current()` at boot. To change
settings, copy the configuration into a separate JSON document, edit the
copy and call `ConfigManager::save(copy.as<JsonObjectConst>())` from one
writer. After a successful save, the web task calls
`ConfigManager::applyFromWeb` to hand the document to the display loop.
Never call that blocking function from the display loop. The previous valid configuration
is kept in `/config.bak`. WLAN credentials are stored separately.

| Field | Accepted values |
| --- | --- |
| version | 1 |
| name | Device name up to 32 bytes, used on the setup page |
| hostname | Single hostname label up to 31 characters |
| timezone | `CET-1CEST,M3.5.0,M10.5.0/3` (Berlin) or `UTC0` |
| colors | background, foreground, accent and danger in `#RRGGBB` |
| startModule | Name of an enabled module |
| rotationSeconds | 0 disables rotation, otherwise 1–86400 seconds |
| modules | Array in navigation order with name, enabled and config per entry |

Each registered module must occur once. WiFi can be disabled in the rotation. The setup portal remains available.
Logo supports logoColor, animationSpeed (20–5000 ms) and animate.
DateTime supports showDate.

## Native modules

### Weather

On an existing device, enable **Wetter** and expand **Optionen** to choose
a city. Search by name or postal code and select a result before saving.
The browser sends the query to [Open-Meteo Geocoding](https://open-meteo.com/en/docs/geocoding-api)
(GeoNames). The selected name and coordinates are part of the LAN-readable
configuration. Berlin is the default.

While enabled, the device sends the coordinates to [Open-Meteo](https://open-meteo.com/)
over HTTPS after clock synchronization. No API key is needed for personal
use. A press toggles current conditions and tomorrow's local minimum and
maximum in °C. Successful requests repeat every 15 minutes. Failed requests
retry after one minute. The last valid reading stays in RAM until restart.

### Adding a module

Use the DateTime pair in `src/modules/` as a template. Define a stable ID,
display title, description, glyph, version, fields and factory. Use
`Role::Normal` for ordinary screens. The factory returns an IcoMod instance
that lives for the entire boot. Each save calls the factory again, so update
the instance with the new options. Use `deactivate()` to pause background
work when the user disables the module. Add the header and definition to
`src/ModuleSettings.h` and rebuild. The host test uses stub factories.

`GET /api/modules` provides the catalog used by the configuration page.
Checkbox, bounded integer, location and color fields share the same definitions for
defaults, validation and rendering. Existing files gain missing modules at
the end of the list in memory, persisted on the next save. Optional additions
start disabled on existing devices. Renamed IDs, removed modules or changes
to existing fields still need an explicit migration. Keep the module count
within 16 and both JSON documents within their respective 4096-byte pools.

### Local firmware updates (from 0.2.0)

Install the first OTA-capable build over USB with PlatformIO Upload on the
1536 KiB layout. For later updates, build with PlatformIO and select
`.pio/build/esp32doit-devkit-v1/firmware.bin` in System → Firmware aktualisieren.
Save pending edits and export settings first. Enter the current six-digit
PIN displayed on the device. Leave power connected until the new slot
responds. Reload the page to use the new embedded configurator.

Use only trusted builds on a trusted LAN. HTTP carries the PIN unencrypted.
The target marker and ESP image validation do not authenticate the publisher.
The update writes the inactive application slot and changes boot selection
after validation. It cannot change the partition layout. There is no
application-level rollback if a valid image fails to start. Recover via USB
using a known working firmware build without erasing flash or uploading LittleFS.

### Visual module editor (0.10.0)

Open **Editor** for a 128 × 160 layout canvas. Begin with a bundled template,
a blank module or an imported layout-v1 JSON file. Marketplace details and
installed layout modules also offer **Kopie im Editor öffnen**. An installed
copy uses its current settings as defaults.

- Drag a tool onto the canvas or tap to add it in the center. Select a layer
  on the display or in the list. Later layers draw in front of earlier ones.
  Drag a layer by its grip to change the order. The selected layer takes
  priority where it overlaps another layer. Otherwise the frontmost hit wins.
- Move the selected element with the pointer, arrow keys (one pixel), or
  Shift + arrow keys (eight pixels) while the canvas has focus. Snapping
  follows the eight-pixel grid. Backspace and Delete remove a selection.
- **Element** edits geometry, bindings, colors and visibility. **Modul**
  sets title, ID, version and author. **Logik** creates settings, counters
  and actions for clicks or a new day. Use the canvas toolbar to send a tap.
- The editor keeps one last valid draft in this browser. Opening another
  layout replaces it. Use undo/redo within a session or export JSON to keep
  multiple drafts. Edits do not change installed copies.
- **Installieren** opens **Personalisieren**. Confirm there to add a copy
  to the configuration draft. Use **Speichern** under **Module** to commit it.

The editor, demo and Marketplace render layout-v1 locally at 128 × 160 pixels
using the device bitmap font, integer drawing routines and RGB565 palette.
Grid and handles are separate overlays. With the
device unlocked, the editor sends the final position after a drag to a temporary
RAM slot. The device uses live readings while the canvas uses sample data.
Leaving the editor releases the slot. **Personalisieren** shows the actual
device display when connected.

For a hardware regression test, close the editor, set `ICODESK_PIN` in the
current process environment and run `node --test frontend/test/raster.test.js`.
This compares five temporary layouts against the framebuffer at icodesk.local
and checks that the saved configuration remains unchanged. Without the PIN
the hardware test is skipped.

### Declarative layouts (0.7.0)

Choose **Layout** in the Marketplace for six ready-to-use examples. Start
a live trial, change settings, or import your own JSON template. See the
[layout-v1 reference and examples](marketplace/layouts/README.md) for
supported elements, variables, click actions and storage limits.

### Live trials (0.6.0)

Choose **Installieren** or **+1** on a local or GitHub card. Unlock the device if
prompted. A temporary copy runs in RAM even with all eight slots occupied.
Change its settings in the dialog to update the display. Tap the display or
press the encoder for the module action. Arrows, swipes and encoder turns
cycle through enabled modules plus the trial. Automatic rotation pauses.

**Abbrechen**, Escape or hiding the tab restores the previous module.
The device also ends the trial after six seconds without a renewal, on
network loss, a PIN prompt or a configuration change. Only one browser can
hold the trial slot at a time. **Installieren** copies the edited settings
into the draft if a slot is available. Only **Speichern** writes to flash.
In demo mode the trial runs locally in the browser.

### Marketplace (0.5.0)

Opening Marketplace also requests [the public catalog](marketplace/catalog.json)
from GitHub in the browser. The browser sends no device configuration, PIN,
cookies or referrer. GitHub receives the browser's network request, including
its IP address. Use **GitHub** to filter online templates or **Katalog
aktualisieren** to retry. If offline, the last valid list in browser storage
is used alongside the eight bundled modules. Installed copies run on the
device even if the catalog disappears.

Online templates use interval-v1. To publish a template, add an entry to
`marketplace/catalog.json` on main following the existing examples. Use a
unique stable `net-` ID (up to 15 lowercase letters, digits and hyphens in
total), a positive integer revision up to 65535, and an existing category.
The schema-1 catalog allows 64 entries and 64 KiB. Run
`node --test frontend/test/*.test.js` before publishing. Increment the revision
to offer updates. Allow time for GitHub caches to refresh.

Under **Updates**, open **Update verfügbar** and choose the copy to update.
This replaces all its phases, including custom edits. Its title, position,
enabled state and instance ID stay intact. Save to apply, or undo to discard.
Remove online instances before downgrading to 0.4.0.

#### Managing modules

Open **Marketplace** to browse the bundled catalog, filter by category,
inspect a module or import an interval timer. No account or internet access
is required for installation. Select **Installieren** as often as needed.
Under **Module**, expand each copy to edit its display title, settings and
position, disable it or remove it. Select a startup instance under **Gerät**.
**Speichern** applies the whole draft. Undo discards unsaved changes.
The demo saves to this browser. Device mode saves to LittleFS after unlocking.

Eight slots are available in addition to the four native modules. Disabled
copies still occupy a slot. The storage indicator shows serialized draft size
and, on the device, free filesystem space at the time the catalog opened.
The local catalog and rendering code are bundled in firmware. Only settings are
installed. No code from a package runs on the ESP32.

- Pomodoro, Atempause, Intervalltraining and Kaffeetimer repeat editable phases.
- Stoppuhr starts and pauses on tap. Disable and save to reset playback.
- Trink-Erinnerung runs from activation. Tap to acknowledge and restart.
  The overdue message appears on this module, so use rotation to see it regularly.
- Weltzeituhr uses a fixed UTC offset in minutes (-720 to 840), without DST.
- Countdown counts local calendar days to or from a date in 2000–2099.
  Both clock-based modules wait for the device clock.

Backups still use schema version 1. Each new entry has a package identifier
(`moduleId`) and a unique instance identifier in the existing `name` field
(`m-...`), also used by `startModule`. A 0.3.0 `Community` timer keeps its
original identifier and occupies one slot. Export an older backup before
upgrading if you plan to downgrade. Older firmware cannot read new instances.

#### Custom interval files

Try `examples/community/kurztraining.json` via **JSON importieren**.

The interval-v1 engine interprets data only. Files are UTF-8 JSON up to
4096 bytes. Use exactly the keys in the example. Title (1–18 characters)
and phase labels (1–10) use printable ASCII with no leading space.
Supply 1–8 phases, each with integer seconds from 1 through 3599.
The encoder button starts or pauses playback. The sequence repeats, even
when another module is visible. Disabling an instance, changing its cycle length or rebooting resets playback.
The browser preview runs independently from the device.
