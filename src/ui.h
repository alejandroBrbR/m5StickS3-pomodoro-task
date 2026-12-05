#pragma once
#include <Arduino.h>

namespace ui {

enum Screen : uint8_t { TIMER, HEATMAP, SCREEN_COUNT };

void begin();
void draw(Screen s);
void heatmapOlder();  // previous heatmap page
void resetHeatmapPage();
void toast(int delta);  // "+1" / "-1" toast for ~1.2 s
bool toastActive();

}  // namespace ui
