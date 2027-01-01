// GPS and the motion sensor together (board v18, from draft 14 on). Standing still, the position stands still too instead of wandering about.
// Walking, steps and turns steady it. Where GPS drops out for a moment, steps and turns carry it on for a while. In a car or a boat it is GPS alone.
// Metres are east and north of the first place. Axes of the sensor as in motion.h.
#pragma once
#include <math.h>
#include <stdint.h>
struct Steady {
  static constexpr float RAD = .0174532925f; static constexpr uint32_t BRIDGE = 120000, REST = 600000;      // at most so long without GPS: walking, standing
  // --- what the sensor says
  float ux = 0, uy = 0, uz = 0, slow = 1, hi = 0; bool up = false, any = false; uint32_t stepAt = 0, sampleAt = 0; int row = 0; uint32_t steps = 0;       // u: what points up. row: steps in a regular row
  float lean[3] = {0};      // error of the gyroscope about each axis, seen from how it tips against what points up
  float yaw = 0, bias = 0, calm = 0; uint32_t calmAt = 0; float agreed = 0; uint32_t courseAt = 0;      // yaw: where the way leads, degrees clockwise from north. agreed: 0 to 1, how well it follows the course of GPS
  float len = .7f; uint32_t lenSteps = 0; float lenWay = 0;                                    // metres in a step, learned from GPS
  // --- where we are
  bool have = false, lost = false; double lat0 = 0, lon0 = 0; float kx = 1, x = 0, y = 0, farX = 0, farY = 0; float still = 0, rides = 0, far = 0; float ve = 0, vn = 0, drift = 0; uint32_t fixAt = 0, walkedAt = 0, restAt = 0, doneSteps = 0;
  static float turn(float a) { while (a > 180) a -= 360; while (a < -180) a += 360; return a; }

  // 52 times a second. Acceleration in g, turning in degrees a second
  void motion(uint32_t now, float ax, float ay, float az, float gx, float gy, float gz) {
    if (any && (int32_t)(now - sampleAt) < 0) now = sampleAt; float dt = any ? (int32_t)(now - sampleAt) / 1000.f : 0; sampleAt = now; if (dt > .5f) { dt = .02f; up = false; } any = true;
    float m = sqrtf(ax * ax + ay * ay + az * az); if (!up) { ux = ax; uy = ay; uz = az; slow = m; up = m > .5f; return; }
    // what points up: turned along with the gyroscope, and pulled slowly to what the acceleration says
    float wx = (gx - lean[0]) * RAD * dt, wy = (gy - lean[1]) * RAD * dt, wz = (gz - lean[2]) * RAD * dt, nx = ux - (wy * uz - wz * uy), ny = uy - (wz * ux - wx * uz), nz = uz - (wx * uy - wy * ux), k = dt / 1.5f;
    { float ex = ax - nx, ey = ay - ny, ez = az - nz, c = .03f / RAD * dt; lean[0] -= (ey * nz - ez * ny) * c; lean[1] -= (ez * nx - ex * nz) * c; lean[2] -= (ex * ny - ey * nx) * c; for (float& v : lean) v = v > 8 ? 8 : v < -8 ? -8 : v; }
    ux = nx + (ax - nx) * k; uy = ny + (ay - ny) * k; uz = nz + (az - nz) * k; float n = sqrtf(ux * ux + uy * uy + uz * uz); if (n < .1f) { up = false; return; }
    float w = (gx * ux + gy * uy + gz * uz) / n; yaw = turn(yaw - (w - bias) * dt);
    // quite still: what the gyroscope shows now is its own error
    float move = fabsf(m - slow); slow += (m - slow) * dt / .8f; if (move > .03f || fabsf(w - bias) > 6 || fabsf(w - calm) > 1.5f) { calmAt = now; calm += (w - calm) * .2f; } else { calm += (w - calm) * dt; if (now - calmAt > 2000) bias += (calm - bias) * dt; }
    // steps: the body goes up and down about twice a second
    float h = m - slow; hi += (h - hi) * dt / .05f; if (hi < -.04f) armed = true;
    if (armed && hi > .06f) { uint32_t gap = now - stepAt; if (gap > 280) { armed = false; row = gap < 1100 ? row + 1 : 1; stepAt = now; if (row == 4) steps += 4; else if (row > 4) steps++; } }
    if (row && now - stepAt > 1500) row = 0;
  }
  bool armed = false; bool walking(uint32_t now) const { return row >= 4 || (steps && now - stepAt < 2500 && doneSteps != steps); }

  void carry(uint32_t now) {                                // on by the steps since last time
    uint32_t k = steps - doneSteps; doneSteps = steps; if (!k) return; walkedAt = now; still = 0; if (agreed < .5f || rides >= 3) return; float d = k * len; x += d * sinf(yaw * RAD); y += d * cosf(yaw * RAD);
  }
  // With every position of GPS, one or ten a second: what it does goes by the time since the last one (r, in seconds). hdop: how well the satellites stand, 1 is good. Returns whether there is a position
  bool gps(uint32_t now, bool ok, int32_t lat, int32_t lon, float kmh, float course, float hdop) {
    if (!ok) return gone(now); double la = lat / 1e7, lo = lon / 1e7; uint32_t dt = now - fixAt; float r = dt > 800 ? 1 : dt / 1000.f; lost = false;
    if (!have || dt > 1200000 || fabs(la - lat0) > .3 || fabs(lo - lon0) > .3) { lat0 = la; lon0 = lo; kx = cos(la * RAD); x = y = 0; have = true; still = far = 0; fixAt = now; doneSteps = steps; return true; }
    float gx = (float)((lo - lon0) * 111320) * kx, gy = (float)((la - lat0) * 111320); fixAt = now; if (!(hdop >= 1)) hdop = 1; if (hdop > 6) hdop = 6;
    uint32_t k = steps - doneSteps; bool walk = walking(now), fast = kmh > 9 || (kmh > 4 && !walk && hdop < 3); rides = fast ? fminf(rides + r, 6) : fmaxf(rides - r, 0);
    // the way GPS says we go sets the direction right, a little every second, and shows the error of the gyroscope
    if (walk && course >= 0 && kmh > 2.2f && kmh < 9 && hdop < 4) { float e = turn(course - yaw); if (agreed < .05f) { yaw = course; agreed = .1f; } else { yaw = turn(yaw + e * .12f * r); if (fabsf(e) < 60) bias += e * .0025f * r; if (bias > 15) bias = 15; if (bias < -15) bias = -15; agreed += ((fabsf(e) < 50) - agreed) * .12f * r; } courseAt = now;
      if (dt < 2500 && fabsf(e) < 50) { lenSteps += k; lenWay += kmh / 3.6f * dt / 1000; if (lenSteps >= 20) { float l = lenWay / lenSteps; if (l > .35f && l < 1.3f) len += (l - len) * .3f; lenSteps = 0; lenWay = 0; } } }
    if (course >= 0 || kmh < .5f) { float c = course * RAD, v = course < 0 ? 0 : kmh / 3.6f, q = r * .1f; ve += (v * sinf(c) - ve) * q; vn += (v * cosf(c) - vn) * q; } drift = sqrtf(ve * ve + vn * vn);
    carry(now); float dx = gx - x, dy = gy - y, off = sqrtf(dx * dx + dy * dy);
    if (rides >= 3) { x = gx; y = gy; still = far = 0; return true; }
    if (walk || k || now - walkedAt < 3000) { still = 0; float g = agreed > .5f ? .12f : .5f; g /= hdop; if (off > 30) g = far > 5 ? .5f : g * .5f, far += r; else far = 0; g *= r; x += dx * g; y += dy * g; return true; }
    // no steps, but moving the same way for a while: a boat that drifts
    if (drift > .5f) { still = far = 0; x += dx * .4f * r; y += dy * .4f * r; return true; }
    // standing: the middle of what GPS said since then. Only when it stays away for long were we wrong
    if (still < 60) still += r; if (off > 25 * hdop) { if (far == 0 || fabsf(gx - farX) + fabsf(gy - farY) > 20) { far = r; farX = gx; farY = gy; } if ((far += r) > 15) { x = gx; y = gy; far = 0; still = 1; } return true; }
    far = 0; float g = r / (still + 12); x += dx * g; y += dy * g; return true;
  }
  bool gone(uint32_t now) {                                  // no GPS at the moment
    if (!have || !any || now - sampleAt > 2000 || rides >= 3) { doneSteps = steps; return lost = false; } bool walk = steps != doneSteps || now - walkedAt < 3000;
    if (!lost) restAt = now; if (now - fixAt > REST) { have = false; return lost = false; } lost = true; if (walk && (agreed < .5f || now - courseAt > BRIDGE + 60000 || now - fixAt > BRIDGE)) { have = false; doneSteps = steps; return lost = false; }
    carry(now); return true;
  }
  int32_t lat() const { return (int32_t)lround((lat0 + y / 111320) * 1e7); } int32_t lon() const { return (int32_t)lround((lon0 + x / 111320 / kx) * 1e7); }
  void slept() { any = up = false; row = 0; agreed = 0; have = lost = false; ve = vn = drift = 0; }      // the sensor had no power
};
