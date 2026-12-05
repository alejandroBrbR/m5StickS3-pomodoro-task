#pragma once
#include <Arduino.h>

constexpr int HISTORY_DAYS = 400;  // ~57 weeks of history

struct DayRec {
  int32_t day;     // days since 1970-01-01 (local time)
  uint16_t count;  // tasks completed that day
  uint16_t _pad;
};

struct Settings {
  uint8_t workMin;
  uint8_t shortMin;
  uint8_t longMin;
  uint8_t longEvery;
  int32_t lastKnownDay;  // last day with valid time (fallback when there's no clock)
  // Fields below were added later; older saves just lack them (see begin()).
  uint8_t theme;   // theme::Id
  uint8_t wifiOn;  // 1 = connect to WiFi
  uint16_t _pad;
};

namespace store {

extern Settings settings;
extern DayRec history[HISTORY_DAYS];

void begin();
void saveSettings();

void addDone(int32_t day);   // +1 completed task
bool undoDone(int32_t day);  // -1 (if that day has any)
uint16_t countForDay(int32_t day);
uint32_t total();
int streak(int32_t today);

// Iterates valid history: cb(day, count)
template <typename F>
void forEachDay(F cb) {
  for (int i = 0; i < HISTORY_DAYS; i++)
    if (history[i].day > 0 && history[i].count > 0) cb(history[i].day, history[i].count);
}

}  // namespace store
