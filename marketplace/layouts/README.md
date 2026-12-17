# layout-v1

Start with [Minimal Clock](minimal-clock.json) or [Trinktracker](hydration.json).
Use **Marketplace → Paket importieren → Installieren** to personalize a file in RAM.
Installation creates an editable draft. **Speichern** writes settings and
templates. The six examples in this directory are bundled in the local catalog.

## Coordinates and elements

Use a JSON object with engine `layout-v1`, id (1–32 printable ASCII characters),
title (1–18, no leading space), version (1–65535) and an ordered layout array.
Author is optional metadata. Coordinates are pixels from the top left of the
128 × 160 screen. Later entries draw over earlier entries. Every element has
type, x (0–127), y (0–159) and optional color and visible fields.

| type | Other fields |
| --- | --- |
| text, number | value, size (1–5), align (left, center or right), decimals (number only, 0–3) |
| line | x2, y2 |
| rect | width, height, optional fill boolean |
| circle | radius (1–64), optional fill boolean |
| progress | width, height, value, max, optional vertical boolean |
| ring | radius, value, max |

All five geometric types support an optional `stroke` of 1, 3, 5, 7 or 9 pixels.
The default is 1 pixel, except for the ring's progress arc (5 pixels).
At 1 pixel the ring draws only the arc. Rectangle borders stay centered on
the original edge pixels. When opposite strokes meet, the interior closes,
as it does for a circle with a stroke wider than its diameter. Progress bars
reserve space for the fill by expanding the border outwards on narrow bars.
Filled rectangles and circles ignore stroke width.

Use foreground (default), background, accent, danger or a six-digit hex color.
The device uses a 16-color indexed buffer shared during transitions. Keep
each screen to eight colors including its background. Text uses a 6 × 8
pixel cell multiplied by size. Longer lines clip. Use printable ASCII.
The browser uses the same Adafruit GFX classic bitmap font and 6 x 8 cells
as the display. Demo system and weather readings are sample values.

## Data

Use a whole token like `{{time.clock}}` in value, max, color or visible.
There are no scripts, embedded expressions or per-layout network requests.
Missing readings show `--`. False, zero and unavailable readings hide elements
when used as visibility conditions.

- time.hour, time.minute, time.second, time.clock
- date.formatted, date.weekday, date.dayProgress (integer percent)
- system.freeHeap (bytes), system.uptime (seconds), wifi.connected, wifi.rssi
- weather.temperature, weather.code, weather.minimum, weather.maximum.
  Enable the built-in weather module for these values. The last two values
  are tomorrow's forecast, consistent with the native screen.
- settings.KEY and state.KEY

Settings are an array of objects with key, label, type and default.
Types include number (integer min and max required), text (40 characters),
checkbox, color, select (options array), date (2000–2099) and time (HH:MM).
Use alphanumeric keys or underscores, up to 20 characters.

State is a map of initial integers. Actions onClick and onNewDay hold ordered
lists of up to 16 operations per event. Use set, increment, decrement with
a target and integer or token value, or toggle and reset with a target.
Numbers are bounded to ±999999. The day change is checked when displayed.
By default each enabled instance keeps its own state in RAM. Starting with
0.11.0, add `"persist": ["count"]` alongside `"state": {"count": 0}` to
retain a counter. Use unique state keys, excluding pulse targets and the
three counters managed by daily actions. The editor offers **Nach Neustart
behalten** for each eligible counter.

An installed copy writes changed values together after an event. They survive
reboots and disabling the module. A missed day triggers onNewDay once when
the module is next shown with a synchronized clock. Removing the instance
discards its counters. Backups and exports include the selection and starting
values. Live values stay on the device. Trials and editor previews use RAM.

Firmware 0.9.1 adds two optional action fields. A set operation with
`pulseMs` (100 to 60000) reverts to the initial value after the delay.
Repeating the action restarts the delay. A sole onClick toggle of `done`
with `daily: true` manages three counters named done, streak and best.
Initialize all three to zero. A second tap undoes today's completion.
The local calendar determines consecutive days after clock synchronization.
Installed trackers save their history in NVS per instance across restarts.
Trials and previews are temporary. Backups exclude this history.

## Limits and storage

Up to 32 elements, 12 settings, 16 state variables, eight installed instances.
Compact JSON is limited to 8192 bytes per definition and must fit the ESP32's
16 KiB ArduinoJson pool. Rendering checks for changed values at most 10 times
per second between interactions. Only the current installed template needs
to be parsed in RAM. The trial slot has separate temporary storage.

Authenticated POST /api/layout validates a template and returns a content key.
PUT /api/config references the key and carries per-instance values. GET
/api/layout?key=... reads a referenced template. The web backup includes
the templates inline. On successful saves, files used by the current and
previous configurations are retained. Before downgrading, remove all layout
instances and save or restore a compatible backup.
