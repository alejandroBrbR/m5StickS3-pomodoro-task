#pragma once
#include <Arduino.h>

// UI themes: every color the screens use, plus how bright/animated they are.
namespace theme {

enum Id : uint8_t { DARK, LIGHT, ECO, COUNT };

struct Palette {
  // General UI
  uint16_t bg, text, muted, line;
  uint16_t accent;   // green: task counts, positive toasts
  uint16_t alertBg;  // flashing background when a phase ends
  uint16_t heat[5];  // heatmap levels, empty -> busiest
  // Hourglass
  uint16_t sandWork, sandWorkHi, sandWorkLo;
  uint16_t sandBreak, sandBreakHi, sandBreakLo;
  uint16_t glass, glassIn, shine;
  uint16_t wood, woodHi, woodLo;
  // Power
  uint8_t brightness;   // backlight when awake (0-255)
  uint8_t dimLevel;     // backlight when dimmed
  uint32_t dimAfterMs;  // inactivity before dimming
  bool animate;         // sand animation at ~20 fps (off = redraw twice a second)
  bool lowCpu;          // run the CPU at 80 MHz
};

void set(Id id);
Id current();
const Palette& p();
const char* name(Id id);  // label shown on the settings screen

}  // namespace theme
