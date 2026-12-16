# IcoDesk frontend

The device build uses `npm run build:device` and outputs `dist-device`.
PlatformIO runs the same Vite mode automatically. Serve this build from the
ESP32 with the same-origin config and module APIs. Location lookup uses
Open-Meteo from the browser. The PIN is never saved in browser storage.

## Standalone preview

Open dist/index.html directly after building. The page embeds the SVG frames,
Vue runtime, styles and sample configuration. It never writes to the ESP32.
Weather, locations and Wi-Fi details are examples. Preferences are stored in
localStorage under icodesk-preview-1. For persistent settings across browsers
that restrict file URLs, serve the preview on localhost.

Use Node 22 and npm install on a fresh checkout. Run npm run dev for local
development and npm run build to regenerate dist/index.html and its gzip copy.
The source frames come from IcoDesk_Configurator/src/animation. The catalog
and configuration in src are JSON snapshots of the firmware schema.

Drag the grip to reorder modules, or use the controls inside the options.
Click the display for the alternate view. Swipe horizontally to turn the
device. Automatic cycling pauses while module options are open.
