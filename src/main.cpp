// Pixel-art hourglass Pomodoro + GitHub-style heatmap of completed
// tasks, for the M5StickS3.
//
// Buttons:
//   B (side)    click: +1 task completed today (not on settings)  hold: switch screen
//   Hourglass   A click: start/pause            A hold: reset phase
//   Heatmap     A click: older weeks            A hold: undo (-1 today)
//   Settings    A click: next item              A hold: change value
//
// Gestures (IMU):
//   Fully upside down: adds 1 s per second (countdown paused meanwhile).
//   Shaking upside down or face down: adds faster. Shaking upright: removes time.

#include <M5Unified.h>
#include <WiFi.h>

#include "clock.h"
#include "config.h"
#include "flip.h"
#include "menu.h"
#include "net.h"
#include "pomodoro.h"
#include "sound.h"
#include "storage.h"
#include "theme.h"
#include "ui.h"
#include "web.h"

static ui::Screen screen = ui::TIMER;
static uint32_t lastDraw = 0;
static uint32_t lastInput = 0;
static bool dimmed = false;
static bool screenOff = false;
static bool forceDraw = false;  // something changed: redraw now, not at the next frame

// Power: after dimAfterMs (per theme) the backlight dims. If the timer isn't
// running, a minute later the panel turns off and the CPU slows down; a
// button press, a flip gesture or a phase end turns it back on.
static constexpr uint32_t SCREEN_OFF_AFTER_MS = 60000;

static uint32_t cpuMhz() { return screenOff || theme::p().lowCpu ? 80 : 160; }

// M5GFX drives the StickS3 backlight with PWM at 256 Hz, which is audible:
// at any brightness below 100% the backlight circuit hums. Moving the PWM
// above the hearing range (25 kHz) makes it silent.
static void quietBacklight() {
  if (M5.getBoard() != m5::board_t::board_M5StickS3) return;
  auto* panel = M5.Display.getPanel();
  auto* light = panel ? static_cast<lgfx::Light_PWM*>(panel->getLight()) : nullptr;
  if (!light) return;
  auto cfg = light->config();
  cfg.freq = 25000;
  light->config(cfg);
  light->init(theme::p().brightness);
}

static void wake() {
  lastInput = millis();
  if (screenOff) {
    screenOff = false;
    setCpuFrequencyMhz(cpuMhz());
    M5.Display.wakeup();
    forceDraw = true;
  }
  if (dimmed) {
    M5.Display.setBrightness(theme::p().brightness);
    dimmed = false;
  }
}

static void handleButtons() {
  if (M5.BtnA.isPressed() || M5.BtnB.isPressed() || M5.BtnA.wasReleased() || M5.BtnB.wasReleased()) forceDraw = true;
  // A button press means the user is looking at the screen right side up:
  // the IMU uses it to learn which way is "up" for the flip gesture.
  if ((M5.BtnA.wasPressed() || M5.BtnB.wasPressed()) && flip::pose() == flip::NORMAL) flip::learnUpright();

  static bool swallow = false;  // the press that wakes the screen does nothing else
  if (swallow) {
    if (!M5.BtnA.isPressed() && !M5.BtnB.isPressed()) swallow = false;
    return;
  }
  // Side button click: complete a task from the hourglass or the heatmap
  // (not from settings). It works even when the screen is dimmed, so it can
  // be logged mid-pomodoro without a wake-up press.
  if (M5.BtnB.wasClicked()) {
    wake();
    if (screen == ui::SETTINGS) return;
    store::addDone(clockx::today());
    ui::toast(1);
    sound::taskDone();
    return;
  }

  // Any other press on a dimmed screen only wakes it up
  bool any = M5.BtnA.wasPressed() || M5.BtnB.wasPressed();
  if (any && dimmed) {
    wake();
    swallow = !M5.BtnB.isPressed();  // keep B free so a click still counts
    return;
  }
  if (any) wake();

  if (M5.BtnB.wasHold()) {
    screen = (ui::Screen)((screen + 1) % ui::SCREEN_COUNT);
    ui::resetHeatmapPage();
  }

  if (screen == ui::TIMER) {
    if (M5.BtnA.wasClicked()) pomo::toggle();
    if (M5.BtnA.wasHold()) pomo::reset();
  } else if (screen == ui::SETTINGS) {
    // Click: next item. Hold: change the value; numbers keep stepping while held.
    static uint32_t nextRepeat = 0;
    if (M5.BtnA.wasClicked()) menu::next();
    if (M5.BtnA.wasHold() && menu::selected() == menu::WIFI_SETUP) {
      net::toggleSetup();
    } else if (M5.BtnA.wasHold()) {
      menu::change();
      nextRepeat = millis() + 450;
    } else if (M5.BtnA.isHolding() && menu::repeatable() && millis() >= nextRepeat) {
      menu::change();
      nextRepeat = millis() + 250;
    }
  } else {
    if (M5.BtnA.wasClicked()) ui::heatmapOlder();
    if (M5.BtnA.wasHold() && store::undoDone(clockx::today())) {
      ui::toast(-1);
      sound::taskUndo();
    }
  }
}

// Flip gestures: change the timer while one is active, then show the net
// change once the device is back to normal and still.
static void handleFlip() {
  int32_t delta = flip::update();
  flip::Flow f = flip::flow();
  pomo::hold(f == flip::ADDING);  // like a real hourglass, it doesn't count down while refilling
  ui::setFlow(f == flip::ADDING ? ui::FLOW_UP : f == flip::REMOVING ? ui::FLOW_FAST : ui::FLOW_NORMAL);

  if (delta > 0) pomo::addTime(delta);
  if (delta < 0) pomo::removeTime(-delta);
  if (delta) {
    // a click every 10 s changed
    int32_t now = abs(flip::sessionMs()), before = abs(flip::sessionMs() - delta);
    if (now / 10000 != before / 10000) sound::tick();
  }
  if (f != flip::NONE) {
    wake();
    screen = ui::TIMER;  // show the sand moving
  }
  if (f == flip::NONE && flip::pose() == flip::NORMAL && !flip::shaking() && flip::sessionMs() != 0) {
    int32_t ms = flip::sessionMs();
    uint32_t s = (abs(ms) + 500) / 1000;
    char msg[12];
    snprintf(msg, sizeof(msg), "%c%lu:%02lu", ms > 0 ? '+' : '-', (unsigned long)(s / 60), (unsigned long)(s % 60));
    ui::toastText(msg);
    if (ms > 0) sound::timeAdded();
    else sound::timeRemoved();
    flip::resetSession();
  }
}

// Battery on the serial monitor: every minute, and right away when the
// charger is plugged in or out. The power chip is read every 5 s.
static void logBattery() {
  static uint32_t lastRead = 0, lastLog = 0;
  static int lastCharging = -1;
  if (lastRead && millis() - lastRead < 5000) return;
  lastRead = millis();
  int charging = M5.Power.isCharging() == m5::Power_Class::is_charging ? 1 : 0;
  if (charging == lastCharging && millis() - lastLog < 60000) return;
  lastLog = millis();
  lastCharging = charging;
  Serial.printf("[bat] %d%%  %.2f V  %s  (USB %.2f V)\n", (int)M5.Power.getBatteryLevel(),
                M5.Power.getBatteryVoltage() / 1000.0f, charging ? "charging" : "on battery",
                max(0, (int)M5.Power.getVBUSVoltage()) / 1000.0f);
}

// The StickS3 charger only charges while CHG_EN is set in the power chip.
// M5Unified never sets it on this board and the chip keeps the bit across
// resets, so make sure it's on.
static void enableCharging() {
  if (M5.getBoard() != m5::board_t::board_M5StickS3) return;
  bool on = false;
  bool read = M5.Power.M5pm1.getBatteryCharge(&on);
  if (read && !on) M5.Power.setBatteryCharge(true);
  bool now = false;
  M5.Power.M5pm1.getBatteryCharge(&now);
  Serial.printf("[bat] charging %s%s\n", now ? "enabled" : "DISABLED",
                !read ? " (could not read)" : on ? "" : " (was off, turned on)");
}

// Applies settings that need hardware changes, whether they came from the
// settings screen or the web UI. WiFi follows its setting in net::loop().
static void applySettings() {
  const auto& s = store::settings;
  if (s.theme != theme::current()) {
    theme::set((theme::Id)s.theme);
    setCpuFrequencyMhz(cpuMhz());
    if (!screenOff) M5.Display.setBrightness(dimmed ? theme::p().dimLevel : theme::p().brightness);
  }
}

void setup() {
  auto cfg = M5.config();
  cfg.serial_baudrate = 115200;
  M5.begin(cfg);
  sound::begin();
  M5.BtnA.setHoldThresh(700);
  M5.BtnB.setHoldThresh(700);

  store::begin();
  theme::set((theme::Id)store::settings.theme);
  setCpuFrequencyMhz(cpuMhz());
  quietBacklight();
  enableCharging();
  M5.Display.setBrightness(theme::p().brightness);
  clockx::begin();
  pomo::begin();
  ui::begin();
  flip::begin();
  net::begin();

  lastInput = millis();
  Serial.printf("[mem] heap free %u (min %u, largest %u), PSRAM %u/%u free\n", ESP.getFreeHeap(), ESP.getMinFreeHeap(),
                ESP.getMaxAllocHeap(), ESP.getFreePsram(), ESP.getPsramSize());
  ui::draw(screen);
}

void loop() {
  M5.update();
  handleButtons();
  handleFlip();
  applySettings();
  net::loop(store::settings.wifiOn);
  web::loop();
  pomo::loop();
  clockx::loop();
  sound::loop();
  logBattery();

  if (pomo::st.alert) wake();  // keep the screen on while the alert is active
  const theme::Palette& P = theme::p();
  uint32_t idleMs = millis() - lastInput;
  if (!dimmed && idleMs > P.dimAfterMs) {
    M5.Display.setBrightness(P.dimLevel);
    dimmed = true;
  }
  bool busy = pomo::st.running || pomo::st.alert || flip::flow() != flip::NONE || net::setupActive();
  if (dimmed && !screenOff && !busy && idleMs > P.dimAfterMs + SCREEN_OFF_AFTER_MS) {
    M5.Display.setBrightness(0);
    M5.Display.sleep();
    screenOff = true;
    setCpuFrequencyMhz(cpuMhz());
  }

  // Redraw only as often as something on screen changes: the falling sand
  // at ~20 fps while the timer runs (5 fps when dimmed, 2 fps in the eco
  // theme), once a second otherwise (battery, paused timer, lists).
  if (!screenOff) {
    uint32_t interval = 1000;
    if (screen == ui::TIMER && (pomo::st.running || pomo::st.alert || flip::flow() != flip::NONE))
      interval = !P.animate ? 500 : dimmed ? 200 : 50;
    if (ui::toastActive()) interval = min<uint32_t>(interval, 250);
    uint32_t since = millis() - lastDraw;
    if (since >= interval || ((forceDraw || web::dirty) && since >= 40)) {
      web::dirty = false;
      forceDraw = false;
      lastDraw = millis();
      ui::draw(screen, flip::pose() == flip::UPSIDE_DOWN);
    }
  }
  delay(5);
}
