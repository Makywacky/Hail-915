// What the motion sensor (board v18, from draft 14 on) tells: was the Hail just picked up to look at it?
// Axes with the Hail upright, seen from the front: x up, y right, z out of the back. At rest the sensor shows 1 g along whatever points up.
#pragma once
#include <math.h>
#include <stdint.h>
struct Lift {
  bool view = false, armed = false; uint32_t outAt = 0, inAt = 0; float px = 0, py = 0, pz = 0;
  // the top higher than the bottom, the screen turned up, not on its side, and no shaking
  static bool looks(float x, float y, float z) { float m = sqrtf(x * x + y * y + z * z); return m > .8f && m < 1.2f && x > .2f && z < -.4f && fabsf(y) < .45f; }
  // about 12 times a second. True once, when it comes to rest before somebody's eyes after half a second or more in another position
  bool feed(uint32_t now, float x, float y, float z) {
    float d = fabsf(x - px) + fabsf(y - py) + fabsf(z - pz); px = x; py = y; pz = z; view = looks(x, y, z);
    if (!view) { inAt = 0; if (!outAt) outAt = now | 1; if (now - outAt >= 500) armed = true; return false; }
    outAt = 0; if (!inAt || d > .15f) inAt = now | 1; if (!armed || now - inAt < 300 || (int32_t)(now - inAt) < 0) return false; armed = false; return true;
  }
};
