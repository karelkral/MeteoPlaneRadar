# DevOps Dashboard 4.3

A two-screen DevOps dashboard for the **Waveshare ESP32-S3-Touch-LCD-4.3**
(SKU 25948, 800×480 touchscreen), drawn with **LVGL 9**. It also runs on the
**ESP32-S3-Touch-LCD-4.3B** (SKU 27848) – see [Board 4.3B](#board-43b).

Experimental successor of [DevOpsDashboard](../DevOpsDashboard) (round 2.1" /
2.8C boards), which is based on
[MeteoPlaneRadar](https://github.com/petus/MeteoPlaneRadar) by Petr /
chiptron.cz (MIT). The WiFi portal, the web settings page, OTA and the
watchdogs are taken over from there; the display, touch and drawing are new.
Plan and progress: [../Doc/DevOpsDashboard43-plan.md](../Doc/DevOpsDashboard43-plan.md).

## Screens

| # | Screen | Content |
| --- | --- | --- |
| 0 | Dashboard | three panels: **Computers** – half ring with rounded lower ends showing the Poirot computers from the REST API (Waiting blue, Running green, Warning yellow, Error red), `Error / Total` inside, the legend with counts below and a status line (age of the data or the error); **Queue** – waiting / running from `poirotQueueSummary`; **Builds** – demo values for now |
| 1 | Clock | large time and date |

**Swipe left / right** switches between them; the dots in the status bar show
which one is active. The time comes from NTP (the HTTP `Date` header is a
fallback for networks that block NTP).

The status bar of the dashboard shows the name of the active API profile
(`Poirots · Production`). The **⟳ icon** left of the clock refreshes
the data at once; a small spinner replaces it while a download runs, and it is
hidden when the active profile has no API key. The data refresh by themselves every 30 s (configurable). When the
last download failed, or the data are older than three intervals, the ring turns
grey and the status line says why (`401 bad API key`, `404 not found`,
`not JSON (wrong URL?)`, `TLS / network error`, `offline`, ...).

## Build

Everything goes through the arduino-cli **profile** in [sketch.yaml](sketch.yaml),
which pins the versions and makes arduino-cli install its own copy of the core
and the libraries (into `%LOCALAPPDATA%\Arduino15\internal`):

| Package | Version |
| --- | --- |
| esp32 by Espressif (core) | 3.3.12 |
| lvgl | 9.6.0 |
| ESP32_Display_Panel | 1.0.4 |
| ESP32_IO_Expander | 1.1.1 |
| esp-lib-utils | 0.2.3 (must stay below 0.3.0) |
| ArduinoJson | 7.4.3 |

```powershell
DevOpsDashboard43\build.cmd          # compile only (the first build takes ~15 min)
DevOpsDashboard43\build.cmd COM9     # compile and upload
```

Board: *Waveshare ESP32-S3-Touch-LCD-4.3*, PSRAM enabled, 16 MB flash, QIO,
**Partition Scheme: Custom** ([partitions.csv](partitions.csv)), USB CDC On
Boot disabled. `lv_conf.h` and `esp_panel_board_supported_conf.h` sit in the
sketch folder; the core puts the sketch folder on every library's include path.

The binaries land in `DevOpsDashboard43\build\`:

- `DevOpsDashboard43.ino.bin` – for the OTA update page,
- `DevOpsDashboard43.ino.merged.bin` – the complete flash image for USB.

Serial log: 115200 Bd on the USB-C connector marked **USB TO UART**.

Fonts: [src/fonts](src/fonts) holds Inter (SIL OFL 1.1) converted for LVGL.
[tools/gen_fonts.cmd](tools/gen_fonts.cmd) regenerates them (needs Node.js).

### Board 4.3B

Same module, display, touch and backlight wiring as the 4.3, and
ESP32_Display_Panel uses the same settings for both. The difference that
matters: the 4.3B has a **single USB-C (native USB)** and no CH343, so the
serial log needs *USB CDC On Boot* enabled. `build.cmd` builds for the 4.3;
for the 4.3B override the FQBN (core and libraries still come from the profile):

```powershell
$fqbn = "esp32:esp32:waveshare_esp32_s3_touch_lcd_43B:PSRAM=enabled,FlashMode=qio,PartitionScheme=custom,USBMode=hwcdc,CDCOnBoot=cdc"
arduino-cli compile --profile default --fqbn $fqbn --build-path DevOpsDashboard43\build\43b DevOpsDashboard43
arduino-cli upload  --profile default --fqbn $fqbn -p COM11 --input-dir DevOpsDashboard43\build\43b DevOpsDashboard43
```

Arduino IDE: board *Waveshare ESP32-S3-Touch-LCD-4.3B*, PSRAM *Enabled*,
Partition Scheme *Custom*, USB CDC On Boot *Enabled* (this board has no Flash
Size option, 16 MB is fixed). Keep the esp32 core at **3.3.12** – do not accept
the Boards Manager update to 4.0.0.

Verified on the 4.3B: upload over native USB, display start-up, access point
and portal. The RTC, RS485, CAN and isolated I/O are not used. Details:
[programmer's documentation, chapter 2.5](../Doc/DevOpsDashboard43-programatorska-dokumentace.md#25-deska-esp32-s3-touch-lcd-43b).

## First start

1. Flash the firmware and power the board.
2. Join the open WiFi network **`DevOpsDashboard43`** (QR code on the display).
3. The setup page opens by itself (or go to `http://192.168.4.1/`). Pick your
   network, type the password, press **Connect**.
4. The device joins the network and shows the dashboard.

**Factory reset:** press RESET, then within one second press and hold **BOOT**
for 3 s (the screen stays dark; the serial log confirms). BOOT is also a data
line of the display, so it can only be read during that first second.

## Web interface

`http://devopsdashboard43.local/` (or the IP address shown in the serial log):

- **WiFi** – up to three remembered networks.
- **DevOps API** – three fixed profiles, the API key of each, the active profile and
  the refresh interval; **Test** next to each profile tries the saved key
  without changing the dashboard. Details below.
- **Display** – brightness, previous / next screen. The board can only switch
  the backlight on or off, so brightness is a black layer over the picture;
  0 % switches the backlight off.
- **System** – status, firmware update (`/update`), admin password, reboot,
  factory reset.

| Endpoint | Method | Purpose |
| --- | --- | --- |
| `/api/status` | GET | version, board, IP, WiFi, time, heap, PSRAM, running OTA slot (`app`), display health (`lvglAgeMs`, `frames`, `panelResyncs`), API text (`api`) and details (`apiDetail`: state, profile, HTTP code, error, age) and NTP state |
| `/api/config` | GET / POST | `apiProfiles` (GET: `name`, `baseUrl`, `hasKey`, read-only; POST: `key`, `clearKey`), `apiActive`, `apiIntervalSec`, `brightness`; `password` + `newPassword`. The API key is write-only: GET returns only `hasKey`; in POST a non-empty `key` is stored, `"clearKey":true` deletes it, otherwise the stored key stays |
| `/api/apitest` | POST / GET | POST `{"slot":0}` starts a connection test of a saved profile (`202`), GET returns `state` (`idle` / `running` / `done`), `ok`, `httpCode`, `text`, `data` |
| `/api/screen` | POST | `{"index":0}` or `{"step":1}` |
| `/api/scan` | GET | WiFi networks in range |
| `/api/wifi` | POST | `{"ssid":"..","pass":".."}` – remember and connect |
| `/api/wifilist` | POST | `{"nets":[{"ssid":"..","pass":".."}, ...]}` – save without connecting |
| `/api/reboot` | POST | restart |
| `/api/reset` | POST | factory reset (`{"password":".."}` when one is set) |
| `/update` | GET / POST | firmware update (HTTP Basic user `admin` when a password is set) |

## DevOps API

The dashboard shows `GET {baseUrl}/IotDashboard/Poirots` with the
header `X-Api-Key: <key>`; the answer is JSON
`{"poirotComputers":{"total":42,"waiting":0,"running":42,"warning":0,"error":0},"poirotQueueSummary":{"waiting":2319,"running":42}}`.
The ring shows `poirotComputers`, the Queue panel `poirotQueueSummary`.

- **Profiles:** three fixed profiles in `API_PROFILE_LIST` in [Config.h](Config.h)
  (DeveProduction, DeveStaging, Production; base URL `https://<api-host>/<Environment>`,
  the firmware adds the endpoint path). The addresses are in the public
  repository, they are not secrets; the API key is. Changing an address means a
  new build and an OTA update. Only `https://` is accepted (compile-time check).
- **Active profile:** chosen on the web page (default Production, also after a
  factory reset); switching drops the old data and fetches at once.
- **API key:** one per profile, entered on the web page (an empty field keeps the
  stored key, the "delete key" checkbox removes it). Stored in NVS in the clear
  (like the WiFi password), never returned by the device and never written to the
  serial log.
- **TLS:** the server certificate is **verified** against the CA bundle built
  into the ESP32 core (`useBuiltinCACertBundle()`), so the key cannot be sniffed
  by a fake server. Emergency switch: `NET_TLS_INSECURE` in [Config.h](Config.h).
- **Task:** the download runs in its own FreeRTOS task ([DevOpsApi.cpp](DevOpsApi.cpp));
  a TLS handshake plus response can take over 20 s, so `loop()` and the display
  never wait for it. After a network error or a 5xx it retries after 5 s.
- Upgrading from a build with free profiles: the old profiles and keys are deleted
  at start, enter the keys again.

## How it works

- [LvPort.cpp](LvPort.cpp) – ESP32_Display_Panel brings up the panel, touch and
  expander from its board definition. LVGL draws in **DIRECT** mode into two
  full-screen frame buffers in PSRAM that swap at the end of a frame (no
  tearing, ~30 FPS, 2–3 ms of drawing per animation frame). The RGB peripheral
  reads them through a 20-line bounce buffer in internal RAM (2 × 32 kB); with
  10 lines the refill sometimes came too late while LVGL was drawing, and the
  panel repeated rows from 20 lines higher (ghost text, streaks, flicker).
- Bounce buffer resync: ESP-IDF 5.5.5 (in core 3.3.12) loses track of which
  bounce buffer to refill after a single lost DMA interrupt (flash write, WiFi
  start, load on the web server), and the whole picture then **stays shifted**
  ([espressif/esp-idf#19070](https://github.com/espressif/esp-idf/issues/19070)).
  [LvPort.cpp](LvPort.cpp) resets the driver's count at every VSYNC, as the
  upstream fix does, so a lost interrupt costs a single frame (a short flash,
  roughly one download in ten). `/api/status` counts them in `panelResyncs`.
  Revisit when the core moves to an ESP-IDF with the fix: the workaround finds
  the private field by its neighbours and switches itself off (serial log
  "resync NOT installed") when the driver layout changes.
- LVGL runs in its own task; `loop()` never draws and changes the UI only
  through `Ui_*` functions, which take the LVGL lock.
- [Ui.cpp](Ui.cpp) – status bar, `lv_tileview` with the screens, overlays (WiFi
  portal with a QR code, messages) and the dimming layer.
- Watchdogs: the task watchdog for `loop()`, plus `loop()` restarts the board
  when the LVGL task (10 s) or the panel's frame counter (3 s) stops.
- Programmer documentation (Czech):
  [../Doc/DevOpsDashboard43-programatorska-dokumentace.md](../Doc/DevOpsDashboard43-programatorska-dokumentace.md).

## Firmware update

Open `/update`, pick `DevOpsDashboard43.ino.bin` (not the *merged* one), or from
the command line:

```powershell
curl.exe -F "update=@DevOpsDashboard43\build\DevOpsDashboard43.ino.bin" http://<ip>/update
```

The display shows "Updating firmware..." for 1.5 s and then goes dark while
the flash is written (with the backlight on, the picture shakes). On success
it shows "Done, restarting..." and restarts; `/api/status` then reports the
other OTA slot in `app`.

**Known issue:** an upload can stall half way ("Empty reply from server"),
mostly the first one after the device has been idle for a minute or more. The
device stays on the old firmware and keeps working – just try again, or flash
over USB. Details and what to try next: the plan, phase 5.2.

## Tested (0.2.0)

- display, touch, swipe, ~30 FPS without tearing
- captive portal with QR code, WiFi scan, connect, reconnect after restart, NTP
- web page, `/api/*`, software dimming 0–100 %, last screen restored
- settings writes to flash without picture glitches
- factory reset with BOOT, restart from the web (`resetReason: software`)
- LVGL watchdog (test build), OTA (works, see the known issue)
- REST API: data every 30 s, verified TLS, `401` (wrong key), `404` (wrong
  path), non-JSON answer, profile switch (old data dropped, fetched at once),
  Test button, the key absent from `/api/config`, `/api/status` and the serial
  log, stable heap between downloads (~133 kB free; ~40 kB less during TLS)
- clean picture while the dashboard redraws (20-line bounce buffer); the picture
  no longer stays shifted (VSYNC resync), about one refresh in ten shows a
  single-frame flash

Not tested yet: WiFi outage, a 24-hour run, the panel-stall branch of the
watchdog. On the development network about one download in seven needed a
retry (TLS handshake or response slower than the timeouts); the retry after 5 s
hides it.

## Licence

MIT – see [LICENSE.txt](LICENSE.txt) (copyright of the original author kept).
The Inter font is under the SIL Open Font License 1.1 ([src/fonts/OFL.txt](src/fonts/OFL.txt)).
