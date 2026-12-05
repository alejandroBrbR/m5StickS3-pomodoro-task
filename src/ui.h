#pragma once
#include <Arduino.h>
#include <M5GFX.h>

namespace ui {

enum Screen : uint8_t { TIMER, HEATMAP, SETTINGS, SCREEN_COUNT };

void begin();
void draw(Screen s, bool upsideDown = false);  // upsideDown rotates the picture 180 deg
M5Canvas& render(Screen s);  // draws off-screen without touching the display
void heatmapOlder();  // previous heatmap page
void resetHeatmapPage();
enum Flow : uint8_t { FLOW_NORMAL, FLOW_UP, FLOW_FAST };
void setFlow(Flow f);  // sand animation: normal, rising (adding time), fast (removing)
void toast(int delta);  // "+1" / "-1" toast for ~1.2 s
void toastText(const char* text, uint32_t ms = 2500);  // e.g. "+3:30"
bool toastActive();

}  // namespace ui
