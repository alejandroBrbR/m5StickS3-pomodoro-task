// Pixel-art hourglass Pomodoro + GitHub-style heatmap of completed
// tasks, for the M5StickS3.
//
// Buttons:
//   B (side)    click: +1 task completed today  hold: switch screen
//   Hourglass   A click: start/pause            A hold: reset phase
//   Heatmap     A click: older weeks            A hold: undo (-1 today)

#include <M5Unified.h>
#include <WiFi.h>

#include "clock.h"
#include "config.h"
#include "pomodoro.h"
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

static void wake() {
  lastInput = millis();
  if (dimmed) {
    M5.Display.setBrightness(BRIGHT);
    dimmed = false;
  }
}

static void handleButtons() {
  static bool swallow = false;  // the press that wakes the screen does nothing else
  if (swallow) {
    if (!M5.BtnA.isPressed() && !M5.BtnB.isPressed()) swallow = false;
    return;
  }
  bool any = M5.BtnA.wasPressed() || M5.BtnB.wasPressed();
  if (any && dimmed) {
    wake();
    swallow = true;
    return;
  }
  if (any) wake();

  // Side button: same behavior on every screen
  if (M5.BtnB.wasClicked()) {
    store::addDone(clockx::today());
    ui::toast(1);
  }
  if (M5.BtnB.wasHold()) {
    screen = (ui::Screen)((screen + 1) % ui::SCREEN_COUNT);
    ui::resetHeatmapPage();
  }

  if (screen == ui::TIMER) {
    if (M5.BtnA.wasClicked()) pomo::toggle();
    if (M5.BtnA.wasHold()) pomo::reset();
  } else {
    if (M5.BtnA.wasClicked()) ui::heatmapOlder();
    if (M5.BtnA.wasHold() && store::undoDone(clockx::today())) ui::toast(-1);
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
  M5.Display.setBrightness(BRIGHT);
  M5.Speaker.setVolume(140);
  M5.BtnA.setHoldThresh(700);
  M5.BtnB.setHoldThresh(700);

  store::begin();
  clockx::begin();
  pomo::begin();
  ui::begin();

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
  handleNetwork();
  web::loop();
  pomo::loop();
  clockx::loop();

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
    ui::draw(screen);
  }
  delay(5);
}
