#pragma once
#include <Arduino.h>

// Hourglass gestures with the IMU:
//   - Fully upside down (screen's top pointing at the floor): adds time.
//   - Shaking while upside down or face down: adds time faster.
//   - Shaking while upright: removes time (the sand falls faster).
namespace flip {

enum Pose : uint8_t { NORMAL, UPSIDE_DOWN, FACE_DOWN };
enum Flow : uint8_t { NONE, ADDING, REMOVING };

void begin();
// Reads the IMU and returns how many ms to add (>0) or remove (<0) this tick.
int32_t update();

Pose pose();
bool shaking();
float intensity();      // 0 = gentle shake .. 1 = hard shake
Flow flow();            // what the current gesture is doing to the timer
int32_t sessionMs();    // net change since the last resetSession()
void resetSession();

// Call on every button press: the user is looking at the screen, so the
// current gravity vector tells us which way is "up" and "face up".
void learnUpright();

}  // namespace flip
