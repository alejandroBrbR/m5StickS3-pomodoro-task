#pragma once
#include <Arduino.h>

// Hourglass gestures with the IMU:
//   - Fully upside down (screen's top pointing at the floor): adds time.
//   - Shaking while upside down or face down: adds time much faster.
namespace flip {

enum Pose : uint8_t { NORMAL, UPSIDE_DOWN, FACE_DOWN };

void begin();
// Reads the IMU and returns how many ms to add to the timer this tick.
uint32_t update();

Pose pose();
bool shaking();
bool active();          // currently adding time
uint32_t sessionAddedMs();  // total added since the last resetSession()
void resetSession();

// Call on every button press: the user is looking at the screen, so the
// current gravity vector tells us which way is "up" and "face up".
void learnUpright();

}  // namespace flip
