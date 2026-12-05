# Hourglass Pomodoro · M5StickS3

Firmware for the M5StickS3 featuring:
- **Pomodoro timer** drawn as a **pixel-art hourglass**: rendered at 45x80 and scaled up 3x. Orange = focus, blue = break.
- **GitHub-style heatmap** of **tasks completed per day** (22 weeks on the device, 53 on the web), plus today, streak and total.
- **Web UI** at `http://pomodoro.local` to control the timer, add or undo tasks, view the heatmap and change the durations.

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
Edit `include/secrets.h` with your WiFi name and password. If you're not in Mexico City, also set your time zone in `include/config.h` (`TZ_INFO`, a POSIX TZ string).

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
- **"sin hora" on the heatmap**: the device has no date yet. Check the WiFi credentials in `include/secrets.h`; once NTP syncs, the date is saved to the built-in RTC.
- **Charge-only cable**: if `make devices` shows nothing, try another USB-C cable.

## Buttons
| | Click | Hold |
|---|---|---|
| **B (side)**, any screen | +1 task completed today | switch screen |
| **A** on the hourglass | start / pause | reset phase |
| **A** on the heatmap | older weeks | undo (-1 today) |

The only sound is an alert when each phase ends. The screen dims after 45 s of inactivity, and the first press only wakes it up.

## Project layout
- `src/pomodoro.*`: state machine (focus / short break / long break).
- `src/ui.cpp`: pixel-art hourglass (portrait) and heatmap (landscape).
- `src/storage.*`: settings and per-day history in NVS (kept across power-off).
- `src/clock.*`: NTP time and the RX8130 RTC.
- `src/web.*`: HTTP server and JSON API.
