#include "menu.h"

#include "storage.h"
#include "theme.h"

namespace menu {

static int sel = 0;

int selected() { return sel; }
void next() { sel = (sel + 1) % COUNT; }

// Steps up by `step`, wrapping from `hi` back to `lo`
static uint8_t cycle(uint8_t v, uint8_t lo, uint8_t hi, uint8_t step) {
  if (v < lo || v >= hi) return lo;
  return min<int>(hi, v + step);
}

void change() {
  auto& s = store::settings;
  switch (sel) {
    case THEME: s.theme = (s.theme + 1) % theme::COUNT; break;
    case WIFI: s.wifiOn = !s.wifiOn; break;
    case WORK: s.workMin = cycle(s.workMin, 5, 90, 5); break;
    case SHORT_BREAK: s.shortMin = cycle(s.shortMin, 1, 30, 1); break;
    case LONG_BREAK: s.longMin = cycle(s.longMin, 5, 60, 5); break;
    case LONG_EVERY: s.longEvery = cycle(s.longEvery, 2, 8, 1); break;
  }
  store::saveSettings();
}

bool repeatable() { return sel >= WORK; }

const char* label(int item) {
  switch (item) {
    case THEME: return "Tema";
    case WIFI: return "WiFi";
    case WORK: return "Foco";
    case SHORT_BREAK: return "Descanso";
    case LONG_BREAK: return "Descanso largo";
    case LONG_EVERY: return "Largo cada";
    default: return "";
  }
}

String value(int item) {
  const auto& s = store::settings;
  switch (item) {
    case THEME: return theme::name((theme::Id)s.theme);
    case WIFI: return s.wifiOn ? "Encendido" : "Apagado";
    case WORK: return String(s.workMin) + " min";
    case SHORT_BREAK: return String(s.shortMin) + " min";
    case LONG_BREAK: return String(s.longMin) + " min";
    case LONG_EVERY: return String(s.longEvery) + " focos";
    default: return "";
  }
}

}  // namespace menu
