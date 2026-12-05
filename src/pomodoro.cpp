#include "pomodoro.h"

#include <M5Unified.h>

#include "storage.h"

namespace pomo {

State st;
static uint32_t lastTick = 0;
static uint32_t alertSince = 0;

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
}

static void beep(int n) {
  for (int i = 0; i < n; i++) {
    M5.Speaker.tone(st.phase == WORK ? 2200 : 1400, 120);
    delay(180);
  }
}

static void finishPhase() {
  if (st.phase == WORK) {
    st.cycle++;
    Phase next = (st.cycle % max<uint8_t>(1, store::settings.longEvery) == 0) ? LONG_BREAK : SHORT_BREAK;
    setPhase(next);
  } else {
    if (st.phase == LONG_BREAK) st.cycle = 0;
    setPhase(WORK);
  }
  st.alert = true;
  alertSince = millis();
  beep(3);
}

void begin() { setPhase(WORK); }

void loop() {
  uint32_t now = millis();
  uint32_t dt = now - lastTick;
  lastTick = now;
  if (st.running) {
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
    beep(1);
  }
  // If durations change from the web and the phase hasn't started, apply them
  if (!st.running && st.remainingMs == st.durationMs && st.durationMs != phaseMs(st.phase)) {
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
