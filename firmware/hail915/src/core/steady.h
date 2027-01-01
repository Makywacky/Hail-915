// GPS and the motion sensor together (board v18, from draft 14 on). Standing still, the position stands still too instead of wandering about.
// Walking, the speed that GPS measures, steps, turns and the compass carry it on, and GPS positions pull it right by as much as they are worth at that moment. Where GPS drops out the rest carries on for a while. In a car it is GPS alone.
// Metres are east and north of the first place. Axes of the sensor as in motion.h.
#pragma once
#include <math.h>
#include <stdint.h>
struct Steady {
  static constexpr float RAD = .0174532925f; static constexpr uint32_t BRIDGE = 120000, FAR = 300000, REST = 600000;      // at most so long without GPS: walking, walking with a compass, standing
#ifdef TUNE
  TUNE
#else
  static constexpr float LAST = 40, WALKS = .8f, STANDS = .02f, DOUBT = 12, STEPS = .5f, HOLD = 15, PULL = 6, NUDGE = .003f;      // seconds that an error of GPS stays (twice), what walking and standing add to P in a second, seconds of doubt, part of the steps beside the speed of GPS, seconds for the grip and the compass
#endif
  // --- what the sensor says
  float ux = 0, uy = 0, uz = 0, slow = 1, hi = 0; bool up = false, any = false; uint32_t stepAt = 0, sampleAt = 0; int row = 0; uint32_t steps = 0;       // u: what points up. row: steps in a regular row
  float lean[3] = {0};      // error of the gyroscope about each axis, seen from how it tips against what points up
  float yaw = 0, bias = 0, calm = 0; uint32_t calmAt = 0; float agreed = 0; uint32_t courseAt = 0;      // yaw: where the way leads, degrees clockwise from north. agreed: 0 to 1, how well it follows the course of GPS
  float len = .7f; uint32_t lenSteps = 0; float lenWay = 0;                                    // metres in a step, learned from GPS
  // --- where we are
  bool have = false, lost = false; double lat0 = 0, lon0 = 0; float kx = 1, x = 0, y = 0, farX = 0, farY = 0; float still = 0, rides = 0, far = 0; float ve = 0, vn = 0, drift = 0; float P = 0; uint32_t fixAt = 0, walkedAt = 0, restAt = 0, doneSteps = 0;      // P: how wrong the place may be, in square metres
  float hold = 0, heldAt[3] = {0}; bool held = false; uint32_t northAt = 0;      // hold: how the Hail is held, the degrees from where it points to where you walk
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
  // Where the Hail points by its compass, about ten times a second and only when the compass is sure. The gyroscope slowly turns away from the truth, the compass does not
  void compass(uint32_t now, float facing) {
    if (facing < 0 || !up) return; float dt = now - northAt > 1000 ? 0 : (now - northAt) / 1000.f; northAt = now; if (agreed < .5f) { held = false; return; } float n = sqrtf(ux * ux + uy * uy + uz * uz), same = (ux * heldAt[0] + uy * heldAt[1] + uz * heldAt[2]) / n, e = turn(facing + hold - yaw);
    if (!held || same < .9f || fabsf(e) > 40) { hold = turn(yaw - facing); held = true; heldAt[0] = ux / n; heldAt[1] = uy / n; heldAt[2] = uz / n; return; }      // in another hand or pocket now
    if (now - courseAt < 3000) hold = turn(hold - e * dt / HOLD); yaw = turn(yaw + e * dt / PULL); bias += e * dt * NUDGE; if (bias > 15) bias = 15; if (bias < -15) bias = -15;
  }
  bool armed = false; bool walking(uint32_t now) const { return row >= 4 || (steps && now - stepAt < 2500 && doneSteps != steps); }

  // on since last time, by the steps and, where there is one, by the speed of GPS (vx, vy metres)
  void carry(uint32_t now, float vx = 0, float vy = 0, bool sky = false) {
    uint32_t k = steps - doneSteps; doneSteps = steps; if (k) { walkedAt = now; still = 0; } bool sure = agreed >= .5f && rides < 3; if (sky) { float s = sure ? STEPS : 0; x += vx * (1 - s); y += vy * (1 - s); if (!sure) return; } if (!k || !sure) return;
    float d = k * len * (sky ? STEPS : 1); x += d * sinf(yaw * RAD); y += d * cosf(yaw * RAD);
  }
  // With every position of GPS, one or ten a second: what it does goes by the time since the last one (r, in seconds). hdop: how well the satellites stand, 1 is good. err: how many metres off the chip thinks it is, 0 if it does not say. Returns whether there is a position
  bool gps(uint32_t now, bool ok, int32_t lat, int32_t lon, float kmh, float course, float hdop, float err = 0) {
    if (!ok) return gone(now); double la = lat / 1e7, lo = lon / 1e7; uint32_t dt = now - fixAt; float r = dt > 800 ? 1 : dt / 1000.f; lost = false;
    if (!have || dt > 1200000 || fabs(la - lat0) > .3 || fabs(lo - lon0) > .3) { lat0 = la; lon0 = lo; kx = cos(la * RAD); x = y = 0; have = true; P = 0; still = far = 0; fixAt = now; doneSteps = steps; return true; }
    float gx = (float)((lo - lon0) * 111320) * kx, gy = (float)((la - lat0) * 111320); fixAt = now; if (!(hdop >= 1)) hdop = 1; if (hdop > 6) hdop = 6;
    uint32_t k = steps - doneSteps; bool walk = walking(now), fast = kmh > 9 || (kmh > 4 && !walk && hdop < 3); rides = fast ? fminf(rides + r, 6) : fmaxf(rides - r, 0);
    // the way GPS says we go sets the direction right, a little every second, and shows the error of the gyroscope
    if (walk && course >= 0 && kmh > 2.2f && kmh < 9 && hdop < 4) { float e = turn(course - yaw); if (agreed < .05f) { yaw = course; agreed = .1f; } else { yaw = turn(yaw + e * .12f * r); if (fabsf(e) < 60) bias += e * .0025f * r; if (bias > 15) bias = 15; if (bias < -15) bias = -15; agreed += ((fabsf(e) < 50) - agreed) * .12f * r; } courseAt = now;
      if (dt < 2500 && fabsf(e) < 50) { lenSteps += k; lenWay += kmh / 3.6f * dt / 1000; if (lenSteps >= 20) { float l = lenWay / lenSteps; if (l > .35f && l < 1.3f) len += (l - len) * .3f; lenSteps = 0; lenWay = 0; } } }
    if (course >= 0 || kmh < .5f) { float c = course * RAD, v = course < 0 ? 0 : kmh / 3.6f, q = r * .1f; ve += (v * sinf(c) - ve) * q; vn += (v * cosf(c) - vn) * q; } drift = sqrtf(ve * ve + vn * vn);
    // what a place from GPS is worth: it is a few metres off and stays so for a while, so many of them in a row tell little more than one
    if (err > 0) hdop = err < 3 ? 1 : err > 60 ? 20 : err / 3; float sig = 3 * hdop, worth = sig * sig * LAST / r; bool moves = walk || k || now - walkedAt < 3000, drifts = !moves && drift > .5f; if (rides >= 3) { doneSteps = steps; x = gx; y = gy; P = sig * sig; still = far = 0; return true; }
    float t = dt > 2500 ? 0 : dt / 1000.f, v = course < 0 ? 0 : kmh / 3.6f; if (moves) { if (t) carry(now, v * sinf(course * RAD) * t, v * cosf(course * RAD) * t, true); else carry(now); P += WALKS * r; still = 0; } else if (drifts) { doneSteps = steps; x += ve * t; y += vn * t; P += WALKS * r; still = 0; } else { doneSteps = steps; P += STANDS * r; if (still < 60) still += r; }
    float dx = gx - x, dy = gy - y, off = sqrtf(dx * dx + dy * dy); if (!P) P = 4 * sig * sig;
    // too far off to be chance: first a reflection, then, when it stays there, we were wrong
    if (off > 3 * sqrtf(P + sig * sig)) { if (far == 0 || (fabsf(gx - farX) + fabsf(gy - farY) > 20 && !moves)) { far = r; farX = gx; farY = gy; } else far += r; if (far < DOUBT) return true; if (P < off * off) P = off * off; } else far = fmaxf(0, far - r);
    float g = P / (P + worth); x += dx * g; y += dy * g; P *= 1 - g; return true;
  }
  bool gone(uint32_t now) {                                  // no GPS at the moment
    if (!have || !any || now - sampleAt > 2000 || rides >= 3) { doneSteps = steps; return lost = false; } bool walk = steps != doneSteps || now - walkedAt < 3000;
    uint32_t most = held && now - northAt < 30000 ? FAR : BRIDGE, k = steps - doneSteps; P += k * .5f;      // what steps miss
    if (!lost) restAt = now; if (now - fixAt > REST) { have = false; return lost = false; } lost = true; if (walk && (agreed < .5f || now - courseAt > most + 60000 || now - fixAt > most)) { have = false; doneSteps = steps; return lost = false; }
    carry(now); return true;
  }
  int32_t lat() const { return (int32_t)lround((lat0 + y / 111320) * 1e7); } int32_t lon() const { return (int32_t)lround((lon0 + x / 111320 / kx) * 1e7); }
  void slept() { any = up = held = false; row = 0; agreed = 0; have = lost = false; ve = vn = drift = 0; }      // the sensor had no power
};
