// Desktop renderer for README screenshots.
//
// Compiles the real src/ui.cpp and src/storage.cpp against small shims
// (sim/include) and writes each screen as a PPM image. Run `make screenshots`.

#include <M5Unified.h>

#include <string>

#include "clock.h"
#include "pomodoro.h"
#include "menu.h"
#include "net.h"
#include "storage.h"
#include "theme.h"
#include "ui.h"

uint32_t g_simMillis = 0;
SimM5 M5;

// ---------------------------------------------------------------- fake clock
static constexpr int32_t TODAY = 20792;  // 2026-12-05 (Saturday)
static bool g_dated = true;    // false: no real date yet (offline day count)
static bool g_setup = false;   // WiFi setup portal running

namespace net {
bool setupActive() { return g_setup; }
const char* apName() { return "Pomodoro-B164"; }
bool hasNetwork() { return true; }
bool notFound() { return false; }
}  // namespace net

namespace clockx {
void begin() {}
void startNtp() {}
void loop() {}
bool valid() { return g_dated; }
int32_t today() { return TODAY; }
int weekday(int32_t day) { return (int)(((day % 7) + 11) % 7); }
void civil(int32_t z, int& y, int& m, int& d) {
  z += 719468;
  const int era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = (unsigned)(z - era * 146097);
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  y = (int)yoe + era * 400;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  d = doy - (153 * mp + 2) / 5 + 1;
  m = mp < 10 ? mp + 3 : mp - 9;
  y += (m <= 2);
}
}  // namespace clockx

// ---------------------------------------------------------------- fake timer
namespace pomo {
State st;
float remainingFraction() { return st.durationMs ? (float)st.remainingMs / st.durationMs : 0; }
const char* phaseName() { return st.phase == WORK ? "FOCO" : st.phase == SHORT_BREAK ? "DESCANSO" : "DESCANSO LARGO"; }
}  // namespace pomo

static void setTimer(pomo::Phase p, int totalMin, int remSec, bool running, uint8_t cycle, bool alert = false) {
  pomo::st.phase = p;
  pomo::st.durationMs = totalMin * 60000u;
  pomo::st.remainingMs = remSec * 1000u;
  pomo::st.running = running;
  pomo::st.cycle = cycle;
  pomo::st.alert = alert;
}

// ---------------------------------------------------------------- sample data
static void seedHistory() {
  uint32_t rng = 12345;
  auto rnd = [&](int n) {
    rng = rng * 1103515245u + 12345u;
    return (int)((rng >> 16) % n);
  };
  for (int32_t d = TODAY - 160; d < TODAY; d++) {
    int wd = clockx::weekday(d);
    bool weekend = wd == 0 || wd == 6;
    if (rnd(100) < (weekend ? 30 : 82)) {
      int n = weekend ? 1 + rnd(3) : 1 + rnd(9);
      for (int i = 0; i < n; i++) store::addDone(d);
    }
  }
  for (int i = 0; i < 4; i++) store::addDone(TODAY);
}

static bool writePpm(M5Canvas& c, const std::string& path) {
  FILE* f = fopen(path.c_str(), "wb");
  if (!f) return false;
  int w = c.width(), h = c.height();
  fprintf(f, "P6\n%d %d\n255\n", w, h);
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      auto px = c.readPixelRGB(x, y);
      uint8_t rgb[3] = {px.R8(), px.G8(), px.B8()};
      fwrite(rgb, 1, 3, f);
    }
  fclose(f);
  printf("wrote %s\n", path.c_str());
  return true;
}

int main(int argc, char** argv) {
  std::string out = argc > 1 ? argv[1] : ".";
  store::begin();
  seedHistory();
  ui::begin();

  // millis values are picked so the sand stream shows grains, nothing blinks
  // and the alert frame is in its "flash" phase.
  g_simMillis = 100000;
  setTimer(pomo::WORK, 25, 15 * 60 + 24, true, 2);
  writePpm(ui::render(ui::TIMER), out + "/focus.ppm");

  setTimer(pomo::SHORT_BREAK, 5, 108, true, 3);
  writePpm(ui::render(ui::TIMER), out + "/break.ppm");

  setTimer(pomo::WORK, 25, 7 * 60 + 41, true, 1);
  ui::toast(1);
  writePpm(ui::render(ui::TIMER), out + "/task-done.ppm");

  // Upside down: the sand rises back into the top bulb
  g_simMillis = 140070;
  setTimer(pomo::WORK, 25, 12 * 60 + 40, true, 1);
  ui::setFlow(ui::FLOW_UP);
  writePpm(ui::render(ui::TIMER), out + "/flip-rising.ppm");

  // Shaking upright: thick, fast stream
  setTimer(pomo::WORK, 25, 9 * 60 + 12, true, 1);
  ui::setFlow(ui::FLOW_FAST);
  writePpm(ui::render(ui::TIMER), out + "/shake-faster.ppm");
  ui::setFlow(ui::FLOW_NORMAL);

  // Flip gesture just ended: the sand refilled and the total is shown
  g_simMillis = 150000;
  setTimer(pomo::WORK, 25, 22 * 60 + 5, true, 1);
  ui::toastText("+3:30");
  writePpm(ui::render(ui::TIMER), out + "/time-added.ppm");

  g_simMillis = 200000 + 400;
  setTimer(pomo::WORK, 25, 25 * 60, false, 0, true);
  writePpm(ui::render(ui::TIMER), out + "/phase-end.ppm");

  g_simMillis = 300000;
  writePpm(ui::render(ui::HEATMAP), out + "/heatmap.ppm");

  // Settings screen, with the focus length selected
  menu::next();
  menu::next();
  menu::next();
  writePpm(ui::render(ui::SETTINGS), out + "/settings.ppm");

  // WiFi setup instructions
  g_setup = true;
  writePpm(ui::render(ui::SETTINGS), out + "/wifi-setup.ppm");
  g_setup = false;

  // Heatmap before the device knows the date: days counted, no labels
  g_dated = false;
  writePpm(ui::render(ui::HEATMAP), out + "/heatmap-offline.ppm");
  g_dated = true;

  // Same hourglass and heatmap in the other themes
  for (auto id : {theme::LIGHT, theme::ECO}) {
    theme::set(id);
    std::string tag = id == theme::LIGHT ? "light" : "eco";
    g_simMillis = 400000;  // past every toast
    setTimer(pomo::WORK, 25, 15 * 60 + 24, true, 2);
    writePpm(ui::render(ui::TIMER), out + "/theme-" + tag + ".ppm");
    writePpm(ui::render(ui::HEATMAP), out + "/heatmap-" + tag + ".ppm");
  }
  theme::set(theme::DARK);
  return 0;
}
