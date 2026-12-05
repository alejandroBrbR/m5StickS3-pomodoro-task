#pragma once
#include <Arduino.h>
#include <M5GFX.h>

namespace ui {

enum Screen : uint8_t { TIMER, HEATMAP, SCREEN_COUNT };

void begin();
void draw(Screen s);
M5Canvas& render(Screen s);  // draws off-screen without touching the display
void heatmapOlder();  // previous heatmap page
void resetHeatmapPage();
void toast(int delta);  // "+1" / "-1" toast for ~1.2 s
bool toastActive();

}  // namespace ui
