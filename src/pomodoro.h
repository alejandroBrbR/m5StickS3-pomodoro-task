#pragma once
#include <Arduino.h>

namespace pomo {

enum Phase : uint8_t { WORK, SHORT_BREAK, LONG_BREAK };

struct State {
  Phase phase = WORK;
  bool running = false;
  bool alert = false;          // phase ended; waiting for the user to continue
  uint32_t durationMs = 0;     // total phase duration
  uint32_t remainingMs = 0;
  uint8_t cycle = 0;           // focus sessions completed in the current set
  bool extended = false;       // time was added with the flip gesture
};

extern State st;

void begin();
void loop();           // advances time; sets st.alert when the phase ends
void toggle();         // start / pause (or continue after an alert)
void reset();          // restarts the current phase
void skip();           // jumps to the next phase without counting it
void addTime(uint32_t ms);     // adds time to the current phase (capped)
void removeTime(uint32_t ms);  // removes time (never below 0)
void hold(bool on);            // pauses the countdown while time is being added
float remainingFraction();  // 1.0 full -> 0.0 empty
const char* phaseName();

}  // namespace pomo
