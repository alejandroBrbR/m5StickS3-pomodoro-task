#include "sound.h"

#include <M5Unified.h>

namespace sound {

struct Note {
  uint16_t freq;  // Hz
  uint16_t ms;    // tone length
  uint16_t gap;   // silence after the tone
};

static constexpr int MAX_NOTES = 4;
static constexpr uint32_t WARMUP_MS = 40;    // let the amp settle before the first note
static constexpr uint32_t COOLDOWN_MS = 80;  // let the last note finish before powering down

static Note seq[MAX_NOTES];
static int count = 0, idx = 0;
static bool active = false;
static uint32_t nextAt = 0;

static void play(std::initializer_list<Note> notes) {
  count = 0;
  for (auto& n : notes)
    if (count < MAX_NOTES) seq[count++] = n;
  idx = 0;
  if (!M5.Speaker.isRunning()) {
    M5.Speaker.begin();
    M5.Speaker.setVolume(140);
    Serial.println("[sound] speaker on");
    nextAt = millis() + WARMUP_MS;
  } else {
    M5.Speaker.stop();
    nextAt = millis();
  }
  active = true;
}

void begin() {
  // Keep the amp off until a sound plays (ending a speaker that never
  // started only logs an I2S error).
  if (M5.Speaker.isRunning()) M5.Speaker.end();
}

void loop() {
  if (!active || (int32_t)(millis() - nextAt) < 0) return;
  if (idx < count) {
    const Note& n = seq[idx++];
    M5.Speaker.tone(n.freq, n.ms);
    nextAt = millis() + n.ms + n.gap;
    if (idx == count) nextAt += COOLDOWN_MS;
  } else if (!M5.Speaker.isPlaying()) {
    M5.Speaker.end();
    active = false;
    Serial.println("[sound] speaker off");
  }
}

void phaseEnd(bool wasWork) {
  uint16_t f = wasWork ? 2200 : 1400;
  play({{f, 120, 60}, {f, 120, 60}, {f, 120, 0}});
}

void reminder() { play({{1800, 100, 0}}); }

void taskDone() { play({{1568, 70, 15}, {2093, 130, 0}}); }

void taskUndo() { play({{700, 80, 0}}); }

void tick() { play({{2600, 15, 0}}); }

void timeAdded() { play({{1319, 60, 10}, {1568, 60, 10}, {2093, 110, 0}}); }

void timeRemoved() { play({{2093, 60, 10}, {1568, 60, 10}, {1319, 110, 0}}); }

}  // namespace sound
