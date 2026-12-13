#include "menu.h"

#include "net.h"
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
    case WIFI: s.wifiOn = (s.wifiOn + 1) % 3; break;  // off -> time sync -> always on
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
    case THEME: return "Theme";
    case WIFI: return "WiFi";
    case WIFI_SETUP: return "WiFi setup";
    case WORK: return "Focus";
    case SHORT_BREAK: return "Short break";
    case LONG_BREAK: return "Long break";
    case LONG_EVERY: return "Long break every";
    default: return "";
  }
}

const char* value(int item, char* buf, size_t len) {
  const auto& s = store::settings;
  switch (item) {
    case THEME: return theme::name((theme::Id)s.theme);
    case WIFI:
      if (s.wifiOn == NET_OFF) return "Off";
      if (!net::hasNetwork()) return "No network";
      if (net::notFound()) return "Not found";
      return s.wifiOn == NET_ALWAYS ? "Always on" : "Time sync";
    case WIFI_SETUP: return net::setupActive() ? "Running" : "Hold A";
    case WORK: snprintf(buf, len, "%u min", s.workMin); return buf;
    case SHORT_BREAK: snprintf(buf, len, "%u min", s.shortMin); return buf;
    case LONG_BREAK: snprintf(buf, len, "%u min", s.longMin); return buf;
    case LONG_EVERY: snprintf(buf, len, "%u sessions", s.longEvery); return buf;
    default: return "";
  }
}

}  // namespace menu
