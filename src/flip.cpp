#include "flip.h"

#include <M5Unified.h>
#include <Preferences.h>
#include <math.h>

#include "config.h"

namespace flip {

// Thresholds are in g (1.0 = gravity).
static constexpr float UPSIDE_MIN = 0.90f;        // gravity along the screen's long axis
static constexpr float UPSIDE_MIN_SHAKING = 0.65f;  // looser while shaking (noisy reading)
static constexpr float OFF_AXIS_MAX = 0.40f;      // ~25 deg tolerance from fully inverted
static constexpr float OFF_AXIS_MAX_SHAKING = 0.60f;
static constexpr float FACE_DOWN_MIN = 0.80f;
static constexpr float FACE_DOWN_MIN_SHAKING = 0.60f;
static constexpr float SHAKE_PEAK = 0.70f;        // jolt beyond gravity that counts as a shake
static constexpr float SHAKE_HARD = 3.00f;        // jolt (g) treated as the hardest shake
static constexpr uint32_t SHAKE_WINDOW_MS = 900;  // 3 jolts within this window = shaking
static constexpr uint32_t SHAKE_HOLD_MS = 400;    // keep "shaking" briefly after the last jolt
static constexpr uint32_t SETTLE_MS = 400;        // must stay upside down this long to start
static constexpr uint32_t RELEASE_MS = 350;       // must look "normal" this long to end a gesture

static bool enabled = false;
static float gx = 0, gy = 0, gz = 1;  // low-pass gravity estimate
// Learned from button presses (see learnUpright). 0 = not learned yet, and
// that gesture stays disabled so a wrong guess can't add time by itself.
static int8_t upSign = 0;    // sign of gy when the device is upright
static int8_t faceSign = 0;  // sign of gz when the screen faces the user / up
static Pose curPose = NORMAL;
static uint32_t poseSince = 0;
static Pose candidate = NORMAL;  // pose being confirmed before switching to it
static uint32_t candidateSince = 0;
static uint32_t peaks[3] = {0, 0, 0};
static bool aboveShake = false;
static float joltMax = 0;       // biggest jolt of the shake in progress
static float joltAvg = 0;       // smoothed size of recent jolts
static uint32_t lastPeak = 0;
static uint32_t lastTick = 0;
static float pendingMs = 0;
static int32_t sessionTotal = 0;
static Preferences prefs;

void begin() {
  enabled = M5.Imu.isEnabled();
  prefs.begin("flip", false);
  upSign = prefs.getChar("up", 0);
  faceSign = prefs.getChar("face", 0);
  lastTick = millis();
}

void learnUpright() {
  if (!enabled) return;
  // Only learn from a clear reading; a device lying flat says nothing about "up".
  if (fabsf(gy) > 0.6f) {
    int8_t s = gy > 0 ? 1 : -1;
    if (s != upSign) {
      upSign = s;
      prefs.putChar("up", s);
    }
  }
  if (fabsf(gz) > 0.6f) {
    int8_t s = gz > 0 ? 1 : -1;
    if (s != faceSign) {
      faceSign = s;
      prefs.putChar("face", s);
    }
  }
}

Pose pose() { return curPose; }

bool shaking() { return lastPeak && millis() - lastPeak < SHAKE_HOLD_MS && peaks[0] && lastPeak - peaks[0] < SHAKE_WINDOW_MS; }

// Upright enough that shaking counts as "shake the sand down"
static bool upright(bool shake) { return upSign && gy * upSign > (shake ? 0.5f : 0.6f); }

Flow flow() {
  bool shake = shaking();
  if (curPose == UPSIDE_DOWN) return (shake || millis() - poseSince >= SETTLE_MS) ? ADDING : NONE;
  if (curPose == FACE_DOWN) return shake ? ADDING : NONE;
  return (shake && upright(shake)) ? REMOVING : NONE;
}

float intensity() {
  if (joltAvg <= SHAKE_PEAK) return 0;
  return min(1.0f, (joltAvg - SHAKE_PEAK) / (SHAKE_HARD - SHAKE_PEAK));
}

int32_t sessionMs() { return sessionTotal; }
void resetSession() { sessionTotal = 0; }

static void detectShake(float ax, float ay, float az) {
  // Jolt = how far the raw reading is from the smoothed gravity vector
  float dx = ax - gx, dy = ay - gy, dz = az - gz;
  float jolt = sqrtf(dx * dx + dy * dy + dz * dz);
  bool above = jolt > SHAKE_PEAK;
  if (above && !aboveShake) {  // rising edge = one jolt
    peaks[0] = peaks[1];
    peaks[1] = peaks[2];
    peaks[2] = millis();
    lastPeak = peaks[2];
    joltMax = 0;
  }
  if (above) joltMax = max(joltMax, jolt);
  if (!above && aboveShake) {  // falling edge: fold this jolt's size into the average
    joltAvg = joltAvg == 0 ? joltMax : joltAvg * 0.6f + joltMax * 0.4f;
  }
  aboveShake = above;
  if (!shaking() && !above) joltAvg = 0;  // a new shake starts from scratch
}

static Pose classify(bool shake) {
  float up = gy * upSign;      // +1 upright, -1 upside down (0 if not learned)
  float face = gz * faceSign;  // +1 face up, -1 face down (0 if not learned)
  float upMin = shake ? UPSIDE_MIN_SHAKING : UPSIDE_MIN;
  float offMax = shake ? OFF_AXIS_MAX_SHAKING : OFF_AXIS_MAX;
  if (upSign && up < -upMin && fabsf(gx) < offMax && fabsf(gz) < offMax) return UPSIDE_DOWN;
  if (faceSign && face < -(shake ? FACE_DOWN_MIN_SHAKING : FACE_DOWN_MIN)) return FACE_DOWN;
  return NORMAL;
}

int32_t update() {
  if (!enabled) return 0;
  uint32_t now = millis();
  float dt = (now - lastTick) / 1000.0f;
  lastTick = now;
  if (dt > 0.5f) dt = 0.5f;

  if (M5.Imu.update()) {
    auto d = M5.Imu.getImuData();
    float ax = d.accel.x, ay = d.accel.y, az = d.accel.z;
    detectShake(ax, ay, az);
    // Heavy low-pass so shaking doesn't flip the orientation estimate
    const float k = 0.08f;
    gx += (ax - gx) * k;
    gy += (ay - gy) * k;
    gz += (az - gz) * k;
  }

  bool shake = shaking();
  Pose p = classify(shake);
  if (p == curPose) {
    candidate = curPose;
  } else {
    if (p != candidate) {
      candidate = p;
      candidateSince = now;
    }
    // Entering a gesture is immediate (SETTLE_MS applies later); leaving one
    // must be stable, so a noisy reading mid-shake doesn't end it.
    if (p != NORMAL || now - candidateSince >= RELEASE_MS) {
      curPose = p;
      poseSince = now;
      pendingMs = 0;
    }
  }
  float rate = 0;  // seconds of timer per second
  switch (flow()) {
    case ADDING: rate = shake ? FLIP_SHAKE_ADD_SEC_PER_SEC : FLIP_ADD_SEC_PER_SEC; break;
    case REMOVING:  // harder shaking removes more: 1x (gentle) .. MAX_MULT (hard)
      rate = -FLIP_SHAKE_REMOVE_SEC_PER_SEC * (1.0f + (FLIP_SHAKE_REMOVE_MAX_MULT - 1) * intensity());
      break;
    default: pendingMs = 0; return 0;
  }
  pendingMs += rate * 1000.0f * dt;
  int32_t whole = (int32_t)pendingMs;
  pendingMs -= whole;
  sessionTotal += whole;
  return whole;
}

}  // namespace flip
