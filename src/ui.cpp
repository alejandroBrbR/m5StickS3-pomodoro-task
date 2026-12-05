#include "ui.h"

#include <M5Unified.h>
#include <WiFi.h>
#include <math.h>

#include "clock.h"
#include "menu.h"
#include "net.h"
#include "pomodoro.h"
#include "storage.h"
#include "theme.h"

namespace ui {

// Physical screen: 135 x 240. Hourglass is portrait, heatmap and settings
// are landscape. Only one is on screen at a time, so they share a single
// 64.8 KB frame buffer that is reshaped when the orientation changes.
static M5Canvas frame(&M5.Display);

static M5Canvas& frameFor(int w, int h) {
  if (frame.width() != w || frame.height() != h) {
    frame.deleteSprite();
    frame.createSprite(w, h);
  }
  return frame;
}

// "192.168.1.42" without allocating a String every frame
static const char* ipText() {
  static char buf[16];
  IPAddress ip = WiFi.localIP();
  snprintf(buf, sizeof(buf), "%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
  return buf;
}
static int currentRotation = -1;
static int heatPage = 0;  // 0 = most recent weeks
static uint32_t toastUntil = 0;
static int toastDelta = 0;
static char toastMsg[12] = "";
static Flow flowMode = FLOW_NORMAL;

void setFlow(Flow f) { flowMode = f; }

static uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) { return M5.Display.color565(r, g, b); }

void toast(int delta) {
  toastDelta = delta;
  snprintf(toastMsg, sizeof(toastMsg), "%+d", delta);
  toastUntil = millis() + 1200;
}

void toastText(const char* text, uint32_t ms) {
  toastDelta = text[0] == '-' ? -1 : 1;
  snprintf(toastMsg, sizeof(toastMsg), "%s", text);
  toastUntil = millis() + ms;
}
bool toastActive() { return millis() < toastUntil; }

// ---------------------------------------------------------------- battery
// Reading the PMIC goes over I2C, so the value is cached for a few seconds.
struct Battery {
  int level;      // 0..100
  bool charging;
};

static Battery battery() {
  static Battery b = {-1, false};
  static uint32_t last = 0;
  if (b.level < 0 || millis() - last > 5000) {
    last = millis();
    b.level = constrain(M5.Power.getBatteryLevel(), 0, 100);
    b.charging = M5.Power.isCharging();
  }
  return b;
}

static uint16_t batteryColor(const Battery& b) {
  if (b.charging) return rgb(41, 173, 255);
  if (b.level <= 20) return rgb(255, 0, 77);
  if (b.level <= 50) return rgb(255, 163, 0);
  return rgb(0, 228, 54);
}

// Draws a battery icon whose top-left is (x, y). `u` is the size of one
// "pixel" of the icon: 1 on the low-res hourglass canvas, 2 on the heatmap.
// Icon is 8u wide (body 7u + nub 1u) and 5u tall.
static void drawBattery(M5Canvas& c, int x, int y, int u, uint16_t outline) {
  Battery b = battery();
  uint16_t col = batteryColor(b);
  c.drawRect(x, y, 7 * u, 5 * u, outline);
  c.fillRect(x + 7 * u, y + u, u, 3 * u, outline);
  // 5 segments inside, one per 20%; while charging they fill up in a loop
  int segs = (b.level + 19) / 20;
  if (b.charging) segs = (int)((millis() / 500) % 6);
  for (int i = 0; i < segs && i < 5; i++) c.fillRect(x + u + i * u, y + u, u, 3 * u, col);
}

// ---------------------------------------------------------------- 3x5 font
// Each glyph: 5 rows of 3 bits (bit 2 = left column).
struct Glyph {
  char c;
  uint8_t rows[5];
};
static const Glyph FONT[] = {
    {'0', {7, 5, 5, 5, 7}}, {'1', {2, 6, 2, 2, 7}}, {'2', {7, 1, 7, 4, 7}}, {'3', {7, 1, 7, 1, 7}},
    {'4', {5, 5, 7, 1, 1}}, {'5', {7, 4, 7, 1, 7}}, {'6', {7, 4, 7, 5, 7}}, {'7', {7, 1, 1, 2, 2}},
    {'8', {7, 5, 7, 5, 7}}, {'9', {7, 5, 7, 1, 7}}, {':', {0, 2, 0, 2, 0}}, {'+', {0, 2, 7, 2, 0}},
    {'-', {0, 0, 7, 0, 0}}, {'%', {5, 1, 2, 4, 5}}, {'A', {2, 5, 7, 5, 5}}, {'C', {7, 4, 4, 4, 7}},
    {'D', {6, 5, 5, 5, 6}}, {'E', {7, 4, 6, 4, 7}}, {'F', {7, 4, 6, 4, 4}}, {'G', {7, 4, 5, 5, 7}},
    {'H', {5, 5, 7, 5, 5}}, {'L', {4, 4, 4, 4, 7}}, {'N', {6, 5, 5, 5, 5}}, {'O', {7, 5, 5, 5, 7}},
    {'P', {6, 5, 6, 4, 4}}, {'R', {6, 5, 6, 5, 5}}, {'S', {7, 4, 7, 1, 7}}, {'T', {7, 2, 2, 2, 2}},
    {'U', {5, 5, 5, 5, 7}}, {'Y', {5, 5, 2, 2, 2}}, {'!', {2, 2, 2, 0, 2}},
};

static const Glyph* glyph(char c) {
  for (auto& g : FONT)
    if (g.c == c) return &g;
  return nullptr;
}

static int glyphW(char c) { return (c == ':' || c == '!') ? 1 : 3; }

static int textW(const char* s, int scale) {
  int w = 0;
  for (const char* p = s; *p; p++) w += (glyphW(*p) + 1) * scale;
  return w ? w - scale : 0;
}

static void pixText(M5Canvas& c, int x, int y, const char* s, uint16_t col, int scale = 1) {
  for (const char* p = s; *p; p++) {
    const Glyph* g = glyph(*p);
    int gw = glyphW(*p);
    if (g) {
      int shift = gw == 1 ? 1 : 0;  // narrow glyphs use the middle column
      for (int r = 0; r < 5; r++)
        for (int k = 0; k < gw; k++)
          if (g->rows[r] & (4 >> (k + shift))) c.fillRect(x + k * scale, y + r * scale, scale, scale, col);
    }
    x += (gw + 1) * scale;
  }
}

// ---------------------------------------------------------------- pixel-art hourglass
// Drawn on a 45x80 canvas and scaled 3x without smoothing (135x240).
namespace hg {
constexpr int PX = 3;
constexpr int W = 135 / PX, H = 240 / PX;  // 45 x 80
constexpr int CX = 22;
constexpr int TOP = 11;   // first inner row
constexpr int NECK = 35;  // neck row
constexpr int BOT = 59;   // last inner row
constexpr int MAXW = 12;  // max half-width
constexpr float FILL = 0.8f;

static M5Canvas lo(&M5.Display);
int hw[H];
float topArea;

void build() {
  for (int y = 0; y < H; y++) hw[y] = 0;
  for (int y = TOP; y <= BOT; y++) {
    float t = y < NECK ? (float)(NECK - y) / (NECK - TOP) : (float)(y - NECK) / (BOT - NECK);
    float s = powf(sinf(t * (float)M_PI / 2), 0.8f);
    hw[y] = (int)(MAXW * s + 0.5f);  // 0 = 1-pixel neck
  }
  topArea = 0;
  for (int y = TOP; y < NECK; y++) topArea += 2 * hw[y] + 1;
  lo.setColorDepth(16);
  lo.createSprite(W, H);
}

// Copy the small canvas to the big one, repeating each pixel PX x PX
static void upscale(M5Canvas& dst) {
  auto* src = (uint16_t*)lo.getBuffer();
  auto* out = (uint16_t*)dst.getBuffer();
  const int DW = W * PX;
  for (int y = 0; y < H; y++) {
    uint16_t* row = out + (y * PX) * DW;
    for (int x = 0; x < W; x++) {
      uint16_t v = src[y * W + x];
      for (int k = 0; k < PX; k++) row[x * PX + k] = v;
    }
    for (int k = 1; k < PX; k++) memcpy(row + k * DW, row, DW * sizeof(uint16_t));
  }
}

void draw(M5Canvas& big) {
  using namespace pomo;
  M5Canvas& c = lo;
  const bool work = st.phase == WORK;
  const theme::Palette& P = theme::p();
  const uint16_t sand = work ? P.sandWork : P.sandBreak;
  const uint16_t sandHi = work ? P.sandWorkHi : P.sandBreakHi;
  const uint16_t sandLo = work ? P.sandWorkLo : P.sandBreakLo;
  const uint16_t glass = P.glass, glassIn = P.glassIn, shine = P.shine;
  const uint16_t wood = P.wood, woodHi = P.woodHi, woodLo = P.woodLo;
  const uint16_t dim = P.muted, green = P.accent, text = P.text;
  // Sand animation clock: frozen when the theme turns animation off
  const uint32_t anim = P.animate ? millis() : 0;

  uint16_t bg = P.bg;
  if (st.alert && (millis() / 400) % 2) bg = P.alertBg;
  c.fillScreen(bg);

  // Header: phase on the left, battery on the right
  const char* label = st.phase == WORK ? "FOCO" : st.phase == SHORT_BREAK ? "DESCANSO" : "LARGO";
  pixText(c, 1, 1, label, sand);
  drawBattery(c, W - 9, 1, 1, glass);

  // Wooden caps and posts
  for (int k = 0; k < 2; k++) {
    int y = k == 0 ? TOP - 3 : BOT + 2;
    c.fillRect(CX - MAXW - 5, y, MAXW * 2 + 11, 2, wood);
    c.drawFastHLine(CX - MAXW - 5, y, MAXW * 2 + 11, woodHi);
    c.drawPixel(CX - MAXW - 5, y + 1, woodLo);
    c.drawPixel(CX + MAXW + 5, y + 1, woodLo);
  }
  c.fillRect(CX - MAXW - 4, TOP - 1, 2, BOT - TOP + 3, wood);
  c.fillRect(CX + MAXW + 3, TOP - 1, 2, BOT - TOP + 3, wood);
  c.drawFastVLine(CX - MAXW - 3, TOP - 1, BOT - TOP + 3, woodLo);
  c.drawFastVLine(CX + MAXW + 4, TOP - 1, BOT - TOP + 3, woodLo);

  // Cycle dots (focus sessions until the long break) on the top cap
  int every = max<int>(1, store::settings.longEvery);
  int done = st.phase == LONG_BREAK ? every : st.cycle % every;
  for (int i = 0; i < every && i < 6; i++) {
    int x = CX - (every - 1) + i * 2;  // centered on the top cap
    c.drawPixel(x, TOP - 3, i < done ? sand : woodLo);
  }

  // Glass interior
  for (int y = TOP; y <= BOT; y++) c.drawFastHLine(CX - hw[y], y, hw[y] * 2 + 1, glassIn);

  float r = remainingFraction();
  float total = topArea * FILL;

  // Top sand (drains from the top toward the neck)
  float target = total * r;
  float acc = 0;
  int levelTop = NECK;
  for (int y = NECK - 1; y >= TOP && acc < target; y--) {
    acc += 2 * hw[y] + 1;
    levelTop = y;
  }
  if (target > 0.5f) {
    for (int y = levelTop; y < NECK; y++) {
      int w = hw[y];
      c.drawFastHLine(CX - w, y, w * 2 + 1, sand);
      // two-tone dither for sand texture
      for (int x = CX - w; x <= CX + w; x++)
        if (((x + y) & 3) == 0) c.drawPixel(x, y, sandLo);
    }
    // surface: light edge and a dip in the center
    c.drawFastHLine(CX - hw[levelTop], levelTop, hw[levelTop] * 2 + 1, sandHi);
    if (r < 0.98f && levelTop < NECK - 2 && flowMode != FLOW_UP) {  // dip where it drains
      c.drawPixel(CX, levelTop, glassIn);
      c.drawPixel(CX, levelTop + 1, sandHi);
    }
  }

  // Bottom sand: base + stepped mound
  float targetB = total * (1.0f - r);
  acc = 0;
  int levelBot = BOT + 1;
  for (int y = BOT; y > NECK && acc < targetB * 0.7f; y--) {
    acc += 2 * hw[y] + 1;
    levelBot = y;
  }
  int peak = levelBot;
  if (targetB > 0.5f) {
    for (int y = levelBot; y <= BOT; y++) {
      int w = hw[y];
      c.drawFastHLine(CX - w, y, w * 2 + 1, sand);
      for (int x = CX - w; x <= CX + w; x++)
        if (((x + y) & 3) == 0) c.drawPixel(x, y, sandLo);
    }
    // mound: each row up is 2 px narrower per side
    float rest = targetB - acc;
    int w = (levelBot <= BOT ? hw[levelBot] : hw[BOT]) - 1;
    int y = levelBot - 1;
    while (rest > 0 && w >= 0 && y > NECK + 1) {
      c.drawFastHLine(CX - w, y, w * 2 + 1, sand);
      c.drawPixel(CX - w, y, sandHi);
      rest -= w * 2 + 1;
      peak = y;
      w -= 2;
      y--;
    }
  }

  // Sand stream
  if (flowMode == FLOW_UP && targetB > 0.5f) {
    // Adding time: grains rise from the pile through the empty bottom bulb
    // and join the top sand at the neck (never drawn over the sand itself)
    int phase = (anim / 70) % 3;
    for (int y = peak - 1; y >= NECK; y--)
      if ((y + phase) % 3 != 0) c.drawPixel(CX, y, sandHi);
  } else if (flowMode == FLOW_FAST && r > 0.001f) {
    // Shaking upright: a thicker, faster stream
    int phase = (anim / 35) % 3;
    for (int y = NECK; y < peak; y++) {
      if ((y + 3 - phase) % 3 != 0) c.drawPixel(CX, y, sandHi);
      if ((y + 4 - phase) % 3 == 0 && y > NECK + 1) {
        c.drawPixel(CX - 1, y, sand);
        c.drawPixel(CX + 1, y, sand);
      }
    }
  } else if (st.running && r > 0.001f && r < 0.999f) {
    // Normal: falling grains
    int phase = (anim / 90) % 3;
    for (int y = NECK; y < peak; y++)
      if ((y + 3 - phase) % 3 != 0) c.drawPixel(CX, y, sandHi);
  }

  // Glass outline (stepped) and shine
  for (int y = TOP; y <= BOT; y++) {
    int a = hw[y], b = y < BOT ? hw[y + 1] : a;
    int lo_ = min(a, b), hi_ = max(a, b);
    c.drawFastHLine(CX - hi_ - 1, y, hi_ - lo_ + 1, glass);
    c.drawFastHLine(CX + lo_ + 1, y, hi_ - lo_ + 1, glass);
  }
  c.drawFastHLine(CX - hw[TOP] - 1, TOP - 1, hw[TOP] * 2 + 3, glass);
  c.drawFastHLine(CX - hw[BOT] - 1, BOT + 1, hw[BOT] * 2 + 3, glass);
  for (int y = TOP + 2; y < TOP + 8; y++) c.drawPixel(CX - hw[y] + 2, y, shine);
  for (int y = BOT - 7; y < BOT - 3; y++) c.drawPixel(CX - hw[y] + 2, y, shine);

  // Remaining time in the pixel font at 2x
  uint32_t s = (st.remainingMs + 999) / 1000;
  char buf[8];
  snprintf(buf, sizeof(buf), "%02lu:%02lu", (unsigned long)(s / 60), (unsigned long)(s % 60));
  bool blink = !st.running && !st.alert && st.remainingMs != st.durationMs && (millis() / 500) % 2;
  pixText(c, (W - textW(buf, 2)) / 2, BOT + 5, buf, blink ? dim : text, 2);

  // Footer: today's tasks
  char foot[16];
  snprintf(foot, sizeof(foot), "HOY %u", store::countForDay(clockx::today()));
  pixText(c, (W - textW(foot, 1)) / 2, H - 5, foot, green);

  // Toast for tasks ("+1") and added time ("+3:30")
  if (toastActive()) {
    const char* t = toastMsg;
    int sc = textW(t, 2) + 6 <= W ? 2 : 1;  // long text drops to 1x to fit
    int tw = textW(t, sc), th = 5 * sc + 4;
    int bx = CX - tw / 2 - 3, by = NECK - th / 2;
    c.fillRect(bx, by, tw + 6, th, P.bg);
    c.drawRect(bx, by, tw + 6, th, toastDelta > 0 ? green : dim);
    pixText(c, bx + 3, by + 2, t, toastDelta > 0 ? green : text, sc);
  } else if (st.alert) {
    c.fillRect(CX - 6, NECK - 5, 13, 11, P.bg);
    c.drawRect(CX - 6, NECK - 5, 13, 11, sand);
    pixText(c, CX - 1, NECK - 2, "A", sand);
  }

  upscale(big);
}
}  // namespace hg

// ---------------------------------------------------------------- heatmap
static int levelFor(int n) {
  if (n <= 0) return 0;
  if (n <= 2) return 1;
  if (n <= 4) return 2;
  if (n <= 7) return 3;
  return 4;
}

static void drawHeatmap(M5Canvas& c) {
  constexpr int W = 240, H = 135;
  constexpr int CELL = 7, STEP = 9, LEFT = 18, GRID_Y = 30;
  constexpr int WEEKS = (W - LEFT - 2) / STEP;  // 24 weeks
  const theme::Palette& P = theme::p();
  const uint16_t* cols = P.heat;
  static const char* MONTHS[] = {"Ene", "Feb", "Mar", "Abr", "May", "Jun", "Jul", "Ago", "Sep", "Oct", "Nov", "Dic"};

  c.fillScreen(P.bg);
  int32_t today = clockx::today();

  c.setFont(&fonts::Font2);
  c.setTextDatum(top_left);
  c.setTextColor(P.text);
  c.drawString("Tareas completadas", 4, 1);
  c.setFont(&fonts::Font0);
  c.setTextDatum(top_right);
  c.setTextColor(P.muted);
  if (heatPage > 0) {
    char page[12];
    snprintf(page, sizeof(page), "-%d sem", heatPage * WEEKS);
    c.drawString(page, W - 24, 5);
  } else if (!clockx::valid()) c.drawString("sin fecha", W - 24, 5);
  else if (WiFi.isConnected()) c.drawString(ipText(), W - 24, 5);
  drawBattery(c, W - 20, 4, 2, P.muted);

  // Without the real date the days still count, but weekdays and months
  // would be made up, so their labels are hidden.
  const bool dated = clockx::valid();
  int wdToday = clockx::weekday(today);
  int32_t lastSat = today + (6 - wdToday) - (int32_t)heatPage * WEEKS * 7;

  c.setTextDatum(middle_left);
  c.setTextColor(P.muted);
  const char* dayLbl[7] = {"", "L", "", "M", "", "V", ""};
  for (int r = 0; r < 7; r++)
    if (dated && dayLbl[r][0]) c.drawString(dayLbl[r], 4, GRID_Y + r * STEP + CELL / 2);

  int prevMonth = -1;
  c.setTextDatum(top_left);
  for (int col = 0; col < WEEKS; col++) {
    int32_t weekSun = lastSat - 6 - (WEEKS - 1 - col) * 7;
    int y0, m0, d0;
    clockx::civil(weekSun, y0, m0, d0);
    if (dated && m0 != prevMonth && d0 <= 7 && col < WEEKS - 1) {
      c.setTextColor(P.muted);
      c.drawString(MONTHS[m0 - 1], LEFT + col * STEP, GRID_Y - 10);
    }
    prevMonth = m0;
    for (int r = 0; r < 7; r++) {
      int32_t d = weekSun + r;
      if (d > today) continue;
      int x = LEFT + col * STEP, y = GRID_Y + r * STEP;
      c.fillRoundRect(x, y, CELL, CELL, 2, cols[levelFor(store::countForDay(d))]);
      if (d == today) c.drawRoundRect(x - 1, y - 1, CELL + 2, CELL + 2, 2, P.text);
    }
  }

  // Legend
  int ly = GRID_Y + 7 * STEP + 2;
  c.setTextDatum(top_right);
  c.setTextColor(P.muted);
  int lx = W - 4 - 5 * STEP - 22;
  c.drawString("Menos", lx - 3, ly);
  for (int i = 0; i < 5; i++) c.fillRoundRect(lx + i * STEP, ly, CELL, CELL, 2, cols[i]);
  c.setTextDatum(top_left);
  c.drawString("Mas", lx + 5 * STEP + 2, ly);

  // Stats
  int sy = H - 22;
  c.drawFastHLine(0, sy - 4, W, P.line);
  char vals[3][12];
  snprintf(vals[0], sizeof(vals[0]), "%u", store::countForDay(today));
  snprintf(vals[1], sizeof(vals[1]), "%dd", store::streak(today));
  snprintf(vals[2], sizeof(vals[2]), "%lu", (unsigned long)store::total());
  const char* lbls[3] = {"Hoy", "Racha", "Total"};
  for (int i = 0; i < 3; i++) {
    int cx = W / 6 + i * W / 3;
    c.setTextDatum(top_center);
    c.setFont(&fonts::Font2);
    c.setTextColor(P.accent);
    c.drawString(vals[i], cx, sy - 1);
    c.setFont(&fonts::Font0);
    c.setTextColor(P.muted);
    c.drawString(lbls[i], cx, sy + 14);
  }

  if (toastActive()) {
    const char* t = toastMsg;
    c.setFont(&fonts::Font4);
    int bw = max(60, (int)c.textWidth(t) + 20);
    c.fillRoundRect(W / 2 - bw / 2, 45, bw, 34, 4, P.bg);
    c.drawRoundRect(W / 2 - bw / 2, 45, bw, 34, 4, toastDelta > 0 ? P.accent : P.muted);
    c.setTextDatum(middle_center);
    c.setTextColor(toastDelta > 0 ? P.accent : P.text);
    c.drawString(t, W / 2, 62);
  }
}

// ---------------------------------------------------------------- settings
static void drawSettings(M5Canvas& c) {
  constexpr int W = 240, H = 135;
  constexpr int ROW = 15, TOPY = 20;
  const theme::Palette& P = theme::p();

  c.fillScreen(P.bg);
  c.setFont(&fonts::Font2);
  c.setTextDatum(top_left);
  c.setTextColor(P.text);
  c.drawString("Settings", 4, 1);
  c.setFont(&fonts::Font0);
  c.setTextDatum(top_right);
  c.setTextColor(P.muted);
  if (WiFi.isConnected()) c.drawString(ipText(), W - 24, 5);
  drawBattery(c, W - 20, 4, 2, P.muted);
  c.drawFastHLine(0, 18, W, P.line);

  if (net::setupActive()) {
    c.setTextDatum(top_left);
    c.setFont(&fonts::Font2);
    c.setTextColor(P.text);
    c.drawString("1. On your phone, join WiFi:", 8, 26);
    c.setTextColor(P.accent);
    c.drawString(net::apName(), 20, 44);
    c.setTextColor(P.text);
    c.drawString("2. Pick your network on the", 8, 66);
    c.drawString("page that opens, or visit:", 8, 82);
    c.setTextColor(P.accent);
    c.drawString("http://192.168.4.1", 20, 98);
    c.setFont(&fonts::Font0);
    c.setTextDatum(bottom_left);
    c.setTextColor(P.muted);
    c.drawString("Hold A: cancel", 4, H - 1);
    return;
  }

  c.setFont(&fonts::Font2);
  char buf[20];
  for (int i = 0; i < menu::COUNT; i++) {
    int y = TOPY + i * ROW;
    bool sel = i == menu::selected();
    if (sel) {
      c.fillRoundRect(2, y, W - 4, ROW - 1, 3, P.line);
      c.fillRect(2, y + 3, 3, ROW - 7, P.accent);
    }
    c.setTextDatum(middle_left);
    c.setTextColor(sel ? P.text : P.muted);
    c.drawString(menu::label(i), 10, y + ROW / 2);
    c.setTextDatum(middle_right);
    c.setTextColor(sel ? P.accent : P.text);
    c.drawString(menu::value(i, buf, sizeof(buf)), W - 8, y + ROW / 2);
  }

  c.setFont(&fonts::Font0);
  c.setTextDatum(bottom_left);
  c.setTextColor(P.muted);
  c.drawString("A: next item     Hold A: change value", 4, H - 1);
}

// ---------------------------------------------------------------- general
void begin() {
  hg::build();
  frame.setColorDepth(16);
  frame.setPsram(true);
  frameFor(135, 240);
}

void heatmapOlder() { heatPage = (heatPage + 1) % 3; }
void resetHeatmapPage() { heatPage = 0; }

M5Canvas& render(Screen s) {
  if (s == TIMER) {
    M5Canvas& c = frameFor(135, 240);
    hg::draw(c);
    return c;
  }
  M5Canvas& c = frameFor(240, 135);
  if (s == SETTINGS) drawSettings(c);
  else drawHeatmap(c);
  return c;
}

void draw(Screen s, bool upsideDown) {
  int rot = (s == TIMER ? 0 : 1) + (upsideDown ? 2 : 0);
  if (rot != currentRotation) {
    M5.Display.setRotation(rot);
    currentRotation = rot;
  }
  render(s).pushSprite(0, 0);
}

}  // namespace ui
