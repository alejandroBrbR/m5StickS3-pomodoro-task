// Pixel-art hourglass Pomodoro + GitHub-style heatmap of completed
// tasks, for the M5StickS3.
//
// Buttons:
//   B (side)    click: +1 task completed today  hold: switch screen
//   Hourglass   A click: start/pause            A hold: reset phase
//   Heatmap     A click: older weeks            A hold: undo (-1 today)
//
// Gestures (IMU):
//   Fully upside down: adds 1 s per second (countdown paused meanwhile).
//   Shaking upside down or face down: adds faster. Shaking upright: removes time.

#include <M5Unified.h>
#include <WiFi.h>

#include "clock.h"
#include "config.h"
#include "flip.h"
#include "pomodoro.h"
#include "sound.h"
#include "storage.h"
#include "ui.h"
#include "web.h"

static ui::Screen screen = ui::TIMER;
static uint32_t lastDraw = 0;
static uint32_t lastInput = 0;
static bool dimmed = false;
static bool netReady = false;

static constexpr uint8_t BRIGHT = 110;
static constexpr uint8_t DIM = 12;
static constexpr uint32_t DIM_AFTER_MS = 45000;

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
  light->init(BRIGHT);
}

static void wake() {
  lastInput = millis();
  if (dimmed) {
    M5.Display.setBrightness(BRIGHT);
    dimmed = false;
  }
}

static void handleButtons() {
  // A button press means the user is looking at the screen right side up:
  // the IMU uses it to learn which way is "up" for the flip gesture.
  if ((M5.BtnA.wasPressed() || M5.BtnB.wasPressed()) && flip::pose() == flip::NORMAL) flip::learnUpright();

  static bool swallow = false;  // the press that wakes the screen does nothing else
  if (swallow) {
    if (!M5.BtnA.isPressed() && !M5.BtnB.isPressed()) swallow = false;
    return;
  }
  // Side button click: complete a task from any screen. It works even when
  // the screen is dimmed, so it can be logged mid-pomodoro without a wake-up press.
  if (M5.BtnB.wasClicked()) {
    wake();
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

static void handleNetwork() {
  if (strlen(WIFI_SSID) == 0) return;
  if (!netReady && WiFi.status() == WL_CONNECTED) {
    netReady = true;
    clockx::startNtp();
    web::begin();
    Serial.printf("WiFi OK: http://%s  (http://%s.local)\n", WiFi.localIP().toString().c_str(), MDNS_NAME);
  }
}

void setup() {
  auto cfg = M5.config();
  cfg.serial_baudrate = 115200;
  M5.begin(cfg);
  quietBacklight();
  M5.Display.setBrightness(BRIGHT);
  sound::begin();
  M5.BtnA.setHoldThresh(700);
  M5.BtnB.setHoldThresh(700);

  store::begin();
  clockx::begin();
  pomo::begin();
  ui::begin();
  flip::begin();

  if (strlen(WIFI_SSID) > 0) {
    WiFi.mode(WIFI_STA);
    WiFi.setHostname(MDNS_NAME);
    WiFi.setAutoReconnect(true);
    WiFi.begin(WIFI_SSID, WIFI_PASS);
  }
  lastInput = millis();
  ui::draw(screen);
}

void loop() {
  M5.update();
  handleButtons();
  handleFlip();
  handleNetwork();
  web::loop();
  pomo::loop();
  clockx::loop();
  sound::loop();

  if (pomo::st.alert) wake();  // keep the screen on while the alert is active
  if (!dimmed && millis() - lastInput > DIM_AFTER_MS) {
    M5.Display.setBrightness(DIM);
    dimmed = true;
  }

  // The hourglass animates at ~20 fps; the heatmap rarely changes
  uint32_t interval = (screen == ui::TIMER || ui::toastActive()) ? 50 : 250;
  if (millis() - lastDraw >= interval || web::dirty) {
    web::dirty = false;
    lastDraw = millis();
    ui::draw(screen, flip::pose() == flip::UPSIDE_DOWN);
  }
  delay(5);
}
