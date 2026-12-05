#include "pomodoro.h"

#include <M5Unified.h>

#include "config.h"
#include "sound.h"
#include "storage.h"

namespace pomo {

State st;
static uint32_t lastTick = 0;
static uint32_t alertSince = 0;
static bool held = false;

static uint32_t phaseMs(Phase p) {
  const auto& s = store::settings;
  uint8_t min = p == WORK ? s.workMin : p == SHORT_BREAK ? s.shortMin : s.longMin;
  return (uint32_t)min * 60000UL;
}

static void setPhase(Phase p) {
  st.phase = p;
  st.durationMs = phaseMs(p);
  st.remainingMs = st.durationMs;
  st.running = false;
  st.extended = false;
}

static void finishPhase() {
  const bool wasWork = st.phase == WORK;
  if (wasWork) {
    st.cycle++;
    Phase next = (st.cycle % max<uint8_t>(1, store::settings.longEvery) == 0) ? LONG_BREAK : SHORT_BREAK;
    setPhase(next);
  } else {
    if (st.phase == LONG_BREAK) st.cycle = 0;
    setPhase(WORK);
  }
  st.alert = true;
  alertSince = millis();
  sound::phaseEnd(wasWork);
}

void begin() { setPhase(WORK); }

void loop() {
  uint32_t now = millis();
  uint32_t dt = now - lastTick;
  lastTick = now;
  if (st.running && !held) {
    if (dt >= st.remainingMs) {
      st.remainingMs = 0;
      finishPhase();
    } else {
      st.remainingMs -= dt;
    }
  }
  // Remind every 30 s while the alert is unacknowledged (up to ~5 min)
  if (st.alert && now - alertSince > 30000 && now - alertSince < 300000) {
    alertSince = now;
    sound::reminder();
  }
  // If durations change from the web and the phase hasn't started, apply them
  if (!st.running && !st.extended && st.remainingMs == st.durationMs && st.durationMs != phaseMs(st.phase)) {
    st.durationMs = st.remainingMs = phaseMs(st.phase);
  }
}

void toggle() {
  if (st.alert) {
    st.alert = false;
    st.running = true;
  } else {
    st.running = !st.running;
  }
  lastTick = millis();
}

void reset() {
  st.alert = false;
  setPhase(st.phase);
}

void skip() {
  st.alert = false;
  if (st.phase == WORK) {
    setPhase(SHORT_BREAK);
  } else {
    if (st.phase == LONG_BREAK) st.cycle = 0;
    setPhase(WORK);
  }
}

void addTime(uint32_t ms) {
  const uint32_t cap = (uint32_t)FLIP_MAX_MIN * 60000UL;
  st.remainingMs = min(cap, st.remainingMs + ms);
  // The sand refills: the glass never holds more than the phase length
  st.durationMs = max(st.durationMs, st.remainingMs);
  st.extended = true;
}

void removeTime(uint32_t ms) {
  // While paused keep at least 1 s, so the phase ends when it's resumed
  uint32_t floor = st.running ? 0 : 1000;
  st.remainingMs = st.remainingMs > ms + floor ? st.remainingMs - ms : min(st.remainingMs, floor);
  st.extended = true;
}

void hold(bool on) { held = on; }

float remainingFraction() {
  if (st.durationMs == 0) return 0;
  return (float)st.remainingMs / (float)st.durationMs;
}

const char* phaseName() {
  switch (st.phase) {
    case WORK: return "FOCO";
    case SHORT_BREAK: return "DESCANSO";
    default: return "DESCANSO LARGO";
  }
}

}  // namespace pomo
