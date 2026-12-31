// A resistive touch panel (board v18): steadies the raw readings and turns them into places on the screen, with a calibration of four crosses.
// Only numbers go in and out, so a test can feed it too. A press works with any glove, a brush of cloth does not count.
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include "gfx.h"
struct Calib {                                             // x = m0 rx + m1 ry + m2, y = m3 rx + m4 ry + m5
  static constexpr uint32_t MAGIC = 0x31434148; uint32_t magic = MAGIC; float m[6] = {W / 3700.f, 0, -W * 200 / 3700.f, 0, -H / 3700.f, H * 3896 / 3700.f};      // a guess that is good enough to start with
  float x(float a, float b) const { return m[0] * a + m[1] * b + m[2]; } float y(float a, float b) const { return m[3] * a + m[4] * b + m[5]; }
  bool good() const { if (magic != MAGIC) return false; for (float v : m) if (!(fabsf(v) < 5000)) return false; return fabsf(m[0] * m[4] - m[1] * m[3]) > 1e-3f; }
  // The best fit for n points. False when they do not lie where such a panel can have them
  bool fit(const float* rx, const float* ry, const float* sx, const float* sy, int n) {
    double ax = 0, ay = 0; for (int i = 0; i < n; i++) { ax += rx[i] / n; ay += ry[i] / n; } double xx = 0, xy = 0, yy = 0, u[2] = {0}, v[2] = {0}, c[2] = {0};
    for (int i = 0; i < n; i++) { double a = rx[i] - ax, b = ry[i] - ay; xx += a * a; xy += a * b; yy += b * b; u[0] += a * sx[i]; v[0] += b * sx[i]; u[1] += a * sy[i]; v[1] += b * sy[i]; c[0] += sx[i] / n; c[1] += sy[i] / n; }
    double det = xx * yy - xy * xy; if (det < 1e9) return false; Calib k; for (int i = 0; i < 2; i++) { double p = (u[i] * yy - v[i] * xy) / det, q = (v[i] * xx - u[i] * xy) / det; k.m[i * 3] = p; k.m[i * 3 + 1] = q; k.m[i * 3 + 2] = c[i] - p * ax - q * ay; }
    if (!k.good()) return false; for (int i = 0; i < n; i++) if (hypotf(k.x(rx[i], ry[i]) - sx[i], k.y(rx[i], ry[i]) - sy[i]) > 9) return false; *this = k; return true;
  }
};
struct Press {
  static constexpr int ON = 130, HOLD = 80, NEAR = 170, JUMP = 420;      // of 4095. Untouched the chip can read up to about 80
  float x = 0, y = 0;                                      // where, in raw numbers
  // One reading every 16 ms or so. z: pressure. Returns -1 nothing, 0 down, 1 still down, 2 up
  int feed(int z, int rx, int ry) {
    bool ok = z >= (down ? HOLD : ON) && rx > 20 && ry > 20 && rx < 4075 && ry < 4075;
    if (!ok) { have = false; if (!down) return -1; if (++gone < 2) return 1; down = false; return 2; }
    gone = 0;
    if (!down) { if (!have || fabsf(rx - px) > NEAR || fabsf(ry - py) > NEAR) { have = true; px = rx; py = ry; return -1; } down = true; have = false; sx = x = (rx + px) / 2; sy = y = (ry + py) / 2; return 0; }       // two readings that agree
    x = sx; y = sy;                                        // one reading behind: while the finger lifts, the last one is wrong
    float dx = rx - sx, dy = ry - sy, d = fmaxf(fabsf(dx), fabsf(dy)); if (d > JUMP && !(have && fabsf(rx - px) < NEAR && fabsf(ry - py) < NEAR)) { have = true; px = rx; py = ry; return 1; }        // a single jump is noise
    have = false; float k = d < 50 ? .3f : .75f; sx += dx * k; sy += dy * k; return 1;
  }
  void reset() { down = have = false; gone = 0; }
 private: bool down = false, have = false; int gone = 0; float px = 0, py = 0, sx = 0, sy = 0;
};
// Four crosses, one after the other. Draws itself, and is done when they fit together.
struct Calibrate {
  bool on = false, again = false, changed = false; uint32_t at = 0; int step = 0; float rx[4], ry[4];
  static int cx(int i) { return i == 1 || i == 2 ? W - 28 : 28; } static int cy(int i) { return i < 2 ? 36 : H - 36; }
  void start(uint32_t now) { on = changed = true; again = false; step = 0; at = now; }
  bool up(uint32_t now, float x, float y, Calib& c) {      // a press ended. True when c is new
    at = now; changed = true; rx[step] = x; ry[step] = y; if (++step < 4) return false;
    float sx[4], sy[4]; for (int i = 0; i < 4; i++) { sx[i] = cx(i); sy[i] = cy(i); } if (c.fit(rx, ry, sx, sy, 4)) { on = false; return true; } step = 0; again = true; return false;
  }
  bool late(uint32_t now) { if (on && (int32_t)(now - at) > 60000) { on = false; return true; } return false; }      // nobody there: go on with what we had
  void draw(uint16_t* px) {
    Gfx g(px); changed = false; g.rect(0, 0, W, H, rgb(0x121514)); int x = cx(step), y = cy(step); uint16_t hot = rgb(0xFF8348), ink = rgb(0xF2F4F1), dim = rgb(0xA3ADA8);
    g.line(x - 16, y, x + 16, y, 2, hot); g.line(x, y - 16, x, y + 16, 2, hot); auto mid = [&](int yy, const char* s, const Font& f, uint16_t c) { g.text((W - widthOf(s, f)) / 2, yy, s, f, c); };
    mid(176, "Adjust the touch screen", B22, ink); mid(216, "Press the middle of the cross", F16, ink); mid(240, "with a pen cap or a fingertip.", F16, ink); char s[24]; snprintf(s, sizeof s, "%d of 4", step + 1); mid(276, s, F16, dim); if (again) mid(306, "That did not fit. Once more.", F16, hot);
  }
};
