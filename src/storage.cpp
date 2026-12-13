#include "storage.h"

#include <Preferences.h>

#include "config.h"

namespace store {

Settings settings;
DayRec history[HISTORY_DAYS];

static Preferences prefs;
static constexpr uint32_t SCHEMA = 2;

static void defaultSettings() {
  settings = {};
  settings.workMin = DEFAULT_WORK_MIN;
  settings.shortMin = DEFAULT_SHORT_MIN;
  settings.longMin = DEFAULT_LONG_MIN;
  settings.longEvery = DEFAULT_LONG_EVERY;
  settings.lastKnownDay = 0;
  settings.theme = 0;
  settings.wifiOn = NET_SYNC;
}

static void saveHistory() { prefs.putBytes("hist", history, sizeof(history)); }
void saveSettings() { prefs.putBytes("cfg", &settings, sizeof(settings)); }

void begin() {
  prefs.begin("pomo", false);
  defaultSettings();
  memset(history, 0, sizeof(history));

  if (prefs.getUInt("schema", 0) != SCHEMA) {
    // Migration: drop the old task list and settings,
    // but keep the heatmap history if present.
    prefs.remove("tasks");
    prefs.remove("ntasks");
    prefs.remove("cfg");
    prefs.putUInt("schema", SCHEMA);
    saveSettings();
  }
  // Settings only grow by appending fields: load whatever prefix was saved
  // and keep the defaults for the rest.
  size_t n = prefs.getBytesLength("cfg");
  if (n > 0 && n <= sizeof(settings)) prefs.getBytes("cfg", &settings, n);
  if (settings.theme > 2) settings.theme = 0;
  if (settings.wifiOn > NET_ALWAYS) settings.wifiOn = NET_SYNC;
  if (prefs.getBytesLength("hist") == sizeof(history)) prefs.getBytes("hist", history, sizeof(history));
}

static DayRec& slotFor(int32_t day) { return history[((day % HISTORY_DAYS) + HISTORY_DAYS) % HISTORY_DAYS]; }

void addDone(int32_t day) {
  if (day <= 0) return;
  DayRec& r = slotFor(day);
  if (r.day != day) {
    r.day = day;
    r.count = 0;
  }
  if (r.count < 0xFFFF) r.count++;
  saveHistory();
}

bool undoDone(int32_t day) {
  if (day <= 0) return false;
  DayRec& r = slotFor(day);
  if (r.day != day || r.count == 0) return false;
  r.count--;
  saveHistory();
  return true;
}

uint16_t countForDay(int32_t day) {
  if (day <= 0) return 0;
  const DayRec& r = slotFor(day);
  return r.day == day ? r.count : 0;
}

uint32_t total() {
  uint32_t t = 0;
  for (auto& r : history)
    if (r.day > 0) t += r.count;
  return t;
}

void shiftOfflineDays(int32_t offset) {
  // Temporary copy on the heap (3.2 KB is a lot for the loop task's stack)
  DayRec* moved = (DayRec*)malloc(sizeof(history));
  if (!moved) return;
  int n = 0;
  for (auto& r : history)
    if (r.day > 0 && r.day < REAL_DAYS_FROM) {
      if (r.count) moved[n++] = r;
      r = {};
    }
  for (int i = 0; i < n; i++) {
    int32_t day = moved[i].day + offset;
    if (day <= 0) continue;
    DayRec& r = slotFor(day);
    if (r.day != day) {
      r.day = day;
      r.count = 0;
    }
    r.count = min<uint32_t>(0xFFFF, r.count + moved[i].count);
  }
  free(moved);
  if (n) saveHistory();
}

int streak(int32_t today) {
  if (today <= 0) return 0;
  int32_t d = today;
  if (countForDay(d) == 0) d--;  // an empty today doesn't break the streak yet
  int s = 0;
  while (countForDay(d) > 0 && s < HISTORY_DAYS) {
    s++;
    d--;
  }
  return s;
}

}  // namespace store
