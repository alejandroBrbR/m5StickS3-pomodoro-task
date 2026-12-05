#include "theme.h"

#include <M5Unified.h>

namespace theme {

static Palette pal;
static Id cur = DARK;

static uint16_t c(uint8_t r, uint8_t g, uint8_t b) { return M5.Display.color565(r, g, b); }

static void build(Id id) {
  Palette& t = pal;
  switch (id) {
    case LIGHT:
      t.bg = c(255, 255, 255);
      t.text = c(36, 41, 47);
      t.muted = c(101, 109, 118);
      t.line = c(208, 215, 222);
      t.accent = c(26, 127, 55);
      t.alertBg = c(255, 231, 190);
      // GitHub light palette
      t.heat[0] = c(235, 237, 240);
      t.heat[1] = c(155, 233, 168);
      t.heat[2] = c(64, 196, 99);
      t.heat[3] = c(48, 161, 78);
      t.heat[4] = c(33, 110, 57);
      t.sandWork = c(245, 140, 0);
      t.sandWorkHi = c(255, 196, 70);
      t.sandWorkLo = c(196, 98, 40);
      t.sandBreak = c(30, 140, 230);
      t.sandBreakHi = c(120, 195, 255);
      t.sandBreakLo = c(20, 80, 150);
      t.glass = c(110, 118, 130);
      t.glassIn = c(228, 235, 243);
      t.shine = c(255, 255, 255);
      t.wood = c(171, 82, 54);
      t.woodHi = c(214, 120, 70);
      t.woodLo = c(120, 60, 40);
      t.brightness = 110;
      t.dimLevel = 12;
      t.dimAfterMs = 45000;
      t.animate = true;
      t.lowCpu = false;
      break;

    case ECO:
      // Dim, low-contrast colors, a darker backlight, no animation and a
      // slower CPU: the battery lasts noticeably longer.
      t.bg = c(0, 0, 0);
      t.text = c(150, 150, 150);
      t.muted = c(75, 75, 75);
      t.line = c(40, 40, 40);
      t.accent = c(40, 140, 60);
      t.alertBg = c(25, 25, 45);
      t.heat[0] = c(18, 20, 24);
      t.heat[1] = c(10, 48, 29);
      t.heat[2] = c(0, 77, 35);
      t.heat[3] = c(27, 117, 46);
      t.heat[4] = c(40, 148, 58);
      t.sandWork = c(160, 100, 20);
      t.sandWorkHi = c(190, 140, 45);
      t.sandWorkLo = c(100, 55, 20);
      t.sandBreak = c(30, 95, 150);
      t.sandBreakHi = c(70, 135, 185);
      t.sandBreakLo = c(20, 50, 80);
      t.glass = c(85, 85, 90);
      t.glassIn = c(0, 0, 0);
      t.shine = c(110, 110, 110);
      t.wood = c(85, 42, 26);
      t.woodHi = c(105, 58, 36);
      t.woodLo = c(50, 25, 15);
      t.brightness = 35;
      t.dimLevel = 5;
      t.dimAfterMs = 15000;
      t.animate = false;
      t.lowCpu = true;
      break;

    default:  // DARK
      t.bg = c(0, 0, 0);
      t.text = c(255, 241, 232);
      t.muted = c(128, 128, 128);
      t.line = c(48, 54, 61);
      t.accent = c(0, 228, 54);
      t.alertBg = c(29, 43, 83);
      // GitHub dark palette
      t.heat[0] = c(22, 27, 34);
      t.heat[1] = c(14, 68, 41);
      t.heat[2] = c(0, 109, 50);
      t.heat[3] = c(38, 166, 65);
      t.heat[4] = c(57, 211, 83);
      t.sandWork = c(255, 163, 0);
      t.sandWorkHi = c(255, 236, 39);
      t.sandWorkLo = c(171, 82, 54);
      t.sandBreak = c(41, 173, 255);
      t.sandBreakHi = c(160, 230, 255);
      t.sandBreakLo = c(29, 43, 83);
      t.glass = c(194, 195, 199);
      t.glassIn = c(17, 20, 38);
      t.shine = c(255, 241, 232);
      t.wood = c(171, 82, 54);
      t.woodHi = c(214, 120, 70);
      t.woodLo = c(95, 47, 38);
      t.brightness = 110;
      t.dimLevel = 12;
      t.dimAfterMs = 45000;
      t.animate = true;
      t.lowCpu = false;
      break;
  }
}

void set(Id id) {
  cur = id < COUNT ? id : DARK;
  build(cur);
}

Id current() { return cur; }

const Palette& p() {
  static bool init = false;
  if (!init) {
    build(cur);
    init = true;
  }
  return pal;
}

const char* name(Id id) {
  switch (id) {
    case LIGHT: return "Light";
    case ECO: return "Energy saver";
    default: return "Dark";
  }
}

}  // namespace theme
