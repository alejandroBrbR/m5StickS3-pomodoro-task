#pragma once
#include <Arduino.h>

// Non-blocking beeps. The speaker amp is only powered while a sound plays:
// M5Unified keeps it on after M5.begin(), which makes it hiss/buzz.
namespace sound {

void begin();  // powers the amp down until it's needed
void loop();   // advances the current sequence and powers down when done

void phaseEnd(bool wasWork);  // three beeps
void reminder();              // one short beep
void taskDone();              // rising two-note chirp
void taskUndo();              // low short beep
void tick();                  // tiny click (each minute added by flipping)
void timeAdded();             // three rising notes when the flip gesture ends
void timeRemoved();           // three falling notes after shaking time away

}  // namespace sound
