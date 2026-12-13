#pragma once
#include <Arduino.h>

constexpr int HISTORY_DAYS = 400;  // ~57 weeks of history

struct DayRec {
  int32_t day;     // days since 1970-01-01 (local time)
  uint16_t count;  // tasks completed that day
  uint16_t _pad;
};

enum WifiMode : uint8_t { NET_OFF = 0, NET_SYNC = 1, NET_ALWAYS = 2 };

struct Settings {
  uint8_t workMin;
  uint8_t shortMin;
  uint8_t longMin;
  uint8_t longEvery;
  int32_t lastKnownDay;  // last day with valid time (fallback when there's no clock)
  // Fields below were added later; older saves just lack them (see begin()).
  uint8_t theme;   // theme::Id
  uint8_t wifiOn;  // WifiMode: 0 off, 1 only to sync the time, 2 always connected
  uint16_t _pad;
  int16_t tzMin;  // UTC offset from the browser, JS style (minutes west of UTC)
  uint8_t tzSet;  // 1 = use tzMin instead of TZ_INFO
  uint8_t _pad2;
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

// Days counted before the device knew the real date (see clockx) are below
// this; once the date is known they are moved by `offset` days.
constexpr int32_t REAL_DAYS_FROM = 19358;  // 2023-01-01
void shiftOfflineDays(int32_t offset);

// Iterates valid history: cb(day, count)
template <typename F>
void forEachDay(F cb) {
  for (int i = 0; i < HISTORY_DAYS; i++)
    if (history[i].day > 0 && history[i].count > 0) cb(history[i].day, history[i].count);
}

}  // namespace store
