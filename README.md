# Hourglass Pomodoro · M5StickS3

Firmware for the M5StickS3 featuring:
- **Pomodoro timer** drawn as a **pixel-art hourglass**: rendered at 45x80 and scaled up 3x. Orange = focus, blue = break.
- **GitHub-style heatmap** of **tasks completed per day** (24 weeks on the device, 53 on the web), plus today, streak and total.
- **Battery indicator** in the top-right corner: 5 segments, green / orange / red by level, filling up in a loop while charging.
- **Web UI** at `http://pomodoro.local` to control the timer, add or undo tasks, view the heatmap and change the durations (with WiFi set to *Always on*).
- **Works without WiFi**: tasks and the heatmap work from the first boot. WiFi is set up from your phone, with no rebuild needed (see [WiFi and date](#wifi-and-date)).

## Install a release

Download `m5sticks3-pomodoro-vX.Y.Z.bin` from [Releases](https://github.com/alejandroBrbR/m5StickS3-pomodoro-task/releases) and flash it at offset `0x0`:
```bash
esptool.py --chip esp32s3 write_flash 0x0 m5sticks3-pomodoro-vX.Y.Z.bin
```
Then set up WiFi from the device (Settings → WiFi setup).

## Screenshots

| Focus | Break | Task completed | Time added (flip) | Phase ended |
|:---:|:---:|:---:|:---:|:---:|
| ![Focus](docs/screenshots/focus.png) | ![Break](docs/screenshots/break.png) | ![Task completed](docs/screenshots/task-done.png) | ![Time added](docs/screenshots/time-added.png) | ![Phase ended](docs/screenshots/phase-end.png) |

**Heatmap** (hold the side button to switch screens):

![Heatmap](docs/screenshots/heatmap.png)

**Web UI** at `http://pomodoro.local`:

![Web UI](docs/screenshots/web.png)

These images are rendered from the real UI code with sample data (`make screenshots`), not photographed.

## Building

### Requirements
- [PlatformIO Core](https://platformio.org/install/cli) (the CLI; VS Code is optional)
- `make` (preinstalled on macOS and Linux)
- A USB-C data cable

The first build downloads the ESP32-S3 toolchain and the M5Unified/M5GFX libraries (a few hundred MB), so it takes a few minutes. Later builds take seconds.

### Quick start
```bash
make setup     # install PlatformIO (skip if you already have `pio`)
make secrets   # create include/secrets.h
```
Edit `include/secrets.h` with your WiFi name and password. This is optional: without it, set up WiFi from the device instead. If you're not in Mexico City, also set your time zone in `include/config.h` (`TZ_INFO`, a POSIX TZ string); setting the time from a browser replaces it.

Then plug in the StickS3 and run:
```bash
make flash     # build, upload and open the serial monitor
```
Once connected to WiFi, the serial monitor prints the device's IP. Open `http://pomodoro.local` (or that IP) in a browser on the same network.

### Make targets
| Command | What it does |
|---|---|
| `make` / `make help` | List all targets |
| `make setup` | Install PlatformIO via `uv` (or `pip`) |
| `make secrets` | Create `include/secrets.h` from the example |
| `make build` | Compile the firmware |
| `make upload` | Compile and flash it to the device |
| `make monitor` | Open the serial monitor (Ctrl+C to exit) |
| `make flash` | `upload` + `monitor` |
| `make size` | Show flash/RAM usage |
| `make devices` | List connected serial ports |
| `make clean` | Delete build output |
| `make erase` | Wipe the whole flash, including saved history (asks first) |
| `make screenshots` | Re-render the images in `docs/screenshots` |
| `make web-preview` | Serve the web UI locally with sample data |

If several devices are connected or the port isn't detected, pass it explicitly:
```bash
make upload PORT=/dev/cu.usbmodem1101
```

### Without make
```bash
pio run                  # build
pio run -t upload        # flash
pio device monitor       # serial monitor
```

### Troubleshooting
- **Device not detected / upload fails**: hold the side button while plugging in USB to enter download mode, then run `make upload` again.
- **"sin fecha" on the heatmap**: the device doesn't know the date yet. Tasks still count; run WiFi setup (or open the web UI) once to set it.
- **Battery status**: the serial monitor (`make monitor`) prints `[bat] 72%  3.95 V  on battery` every minute and whenever the charger is plugged in or out. The web UI shows it in the header.
- **Charge-only cable**: if `make devices` shows nothing, try another USB-C cable.

## Buttons
| | Click | Hold |
|---|---|---|
| **B (side)** | +1 task completed today (with a chirp), on the hourglass and heatmap only | switch screen |
| **A** on the hourglass | start / pause | reset phase |
| **A** on the heatmap | older weeks | undo (-1 today) |
| **A** on settings | next item | change value |

## Settings

Hold the side button to cycle screens: hourglass → heatmap → **settings**. On the settings screen, click **A** to move to the next item and hold **A** to change its value (minutes keep stepping while you hold).

| Setting | Values |
|---|---|
| Theme | Dark, Light, Energy saver |
| WiFi | **Time sync** (default): connects only to set the clock, then turns off. **Always on**: stays connected for the web UI. **Off**. Shows "No network" until one is set up |
| WiFi setup | Hold A to start the setup portal, hold again to cancel |
| Focus | 5–90 min, steps of 5 |
| Short break | 1–30 min |
| Long break | 5–60 min, steps of 5 |
| Long break every | 2–8 focus sessions |

Changes are saved immediately. A timer change applies to the next phase (or right away if the current one hasn't started). The theme and timers can also be changed from the web UI.

![Settings](docs/screenshots/settings.png)

## WiFi and date

**Setting up WiFi without rebuilding**: in Settings, select *WiFi setup* and hold **A**. The device opens its own network, `Pomodoro-XXXX`. Join it from your phone; a page opens (or go to `http://192.168.4.1`) where you pick your network and type its password. The device saves it and connects. A network saved this way takes priority over `include/secrets.h`; builds with `secrets.h` and nothing saved connect like before.

**Date and time zone**: they come from NTP once connected, or from your phone: the setup page and the web UI send the browser's clock and time zone to the device, so the date is set even if your network has no internet. The built-in RTC keeps the date across reboots.

**Offline**: if the device has never had a date, it still counts days with its RTC, so tasks, streak and the heatmap work from the first boot (without month and weekday labels). When the real date arrives, those days are moved to their real dates.

| WiFi setup | Heatmap without a date |
|:---:|:---:|
| ![WiFi setup](docs/screenshots/wifi-setup.png) | ![Heatmap offline](docs/screenshots/heatmap-offline.png) |

### Themes

| Dark | Light | Energy saver |
|:---:|:---:|:---:|
| ![Dark](docs/screenshots/focus.png) | ![Light](docs/screenshots/theme-light.png) | ![Eco](docs/screenshots/theme-eco.png) |

**Energy saver** saves battery: dim low-contrast colors, a darker backlight, the screen dims after 15 s instead of 45 s, the sand stops animating (it redraws twice a second instead of 20 times) and the CPU runs at 80 MHz instead of 160 MHz.

![Light heatmap](docs/screenshots/heatmap-light.png)

## Flip gestures

Like a real hourglass, turning the device over changes the time left in the current phase:

| Gesture | Effect | Animation |
|---|---|---|
| Hold it **fully upside down** (within ~25°) | +1 s per second held; the countdown pauses meanwhile | sand rises back into the top bulb |
| **Shake** it while upside down or **face down** | +5 s per second of shaking | sand rises |
| **Shake** it while **upright** | -5 s per second shaking gently, up to -20 s per second shaking hard | thick, fast stream |

| Rising (upside down) | Shaking upright |
|:---:|:---:|
| ![Rising](docs/screenshots/flip-rising.png) | ![Shaking](docs/screenshots/shake-faster.png) |

While upside down the screen rotates so you can read it. A short click marks every 10 s changed. When the device is back to normal and still, it plays three notes (rising when time was added, falling when removed) and shows the net change, e.g. `+1:30` or `-0:25`. Holding it face down without shaking does nothing, and the timer is capped at 99 min. Shake strength is measured from how big each jolt is (about 0.7 g counts as gentle, 3 g or more as hard). Rates, the hard-shake multiplier and the cap are in `include/config.h` (`FLIP_*`).

The device learns which way is up from your button presses, so the gestures start working after the first press: hold it upright to learn "upside down" (and shaking upright), and lay it face up to learn "face down".

Sounds: a chirp when you complete a task and an alert when each phase ends; nothing else. The speaker amp is powered only while a sound plays, so it doesn't hiss while the timer runs.

The screen dims after 45 s of inactivity. If the timer isn't running, it turns off a minute later and the CPU drops to 80 MHz; a button press, a flip gesture or a phase ending turns it back on. A press of **A** on a dimmed or off screen only wakes it up, but a click on **B** always logs the task, so you can complete one mid-pomodoro without looking.

By default WiFi is only used to keep the clock right: the device connects at boot and once every 24 h, syncs the time from NTP, and turns the radio off again (usually within a few seconds). The RTC keeps the time in between. Set WiFi to *Always on* to use the web UI, at the cost of battery.

If the WiFi network isn't around (say, at the office with your home network configured), the device stops searching after 20 s and retries after 1, 5 and then every 15 minutes, instead of keeping the radio busy. Settings shows WiFi as *Not found* meanwhile. The setup portal closes itself after 10 minutes.

## Project layout
- `src/pomodoro.*`: state machine (focus / short break / long break).
- `src/ui.cpp`: pixel-art hourglass (portrait) and heatmap (landscape).
- `src/storage.*`: settings and per-day history in NVS (kept across power-off).
- `src/clock.*`: NTP / browser time, time zone, offline day count and the RX8130 RTC.
- `src/web.*`: HTTP server, JSON API and WiFi setup page.
- `src/net.*`: WiFi connection, saved network and the setup access point (captive portal).
- `src/flip.*`: IMU flip/shake detection for adding time.
- `src/theme.*`: color palettes and power profile per theme.
- `src/menu.*`: settings screen items and values.
- `src/sound.*`: non-blocking beeps; powers the speaker amp only while playing.
- `sim/`: desktop renderer (shims + `screenshots` PlatformIO env) and a mock web server, used for the screenshots.
