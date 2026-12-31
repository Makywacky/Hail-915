// The resistive touch panel of board v18: noise, spikes, lifting, calibration.
// g++ -std=c++17 test/press_test.cpp hail915/src/core/gfx.cpp -o p && ./p
#include "../hail915/src/core/press.h"
#include <stdlib.h>
#include <vector>
static int bad = 0; static void check(bool ok, const char* s) { printf("  %s  %s\n", ok ? "ok  " : "FAIL", s); bad += !ok; }
static double R(double a) { return (rand() / (double)RAND_MAX * 2 - 1) * a; }
// a panel that is a little turned, stretched and shifted, as they come
struct Panel { double ox, oy, kx, ky, t; bool flipX; void raw(double x, double y, int& a, int& b, double n) { double u = x * cos(t) - y * sin(t), v = x * sin(t) + y * cos(t); a = ox + (flipX ? W - u : u) * kx + R(n); b = oy + (H - v) * ky + R(n); if (a < 0) a = 0; if (b < 0) b = 0; if (a > 4095) a = 4095; if (b > 4095) b = 4095; } };
struct Out { int downs = 0, ups = 0; float x = 0, y = 0, fx = 0, fy = 0; };
static Out press(Press& p, const Calib& c, Panel& q, double x, double y, int ms, double noise, double spikes) {
  Out o; for (int t = -48; t < ms + 80; t += 16) { int z = rand() % 70, a = rand() % 4096, b = rand() % 4096; if (t >= 0 && t < ms) { z = t < 16 ? 100 + rand() % 200 : 400 + rand() % 600; q.raw(x, y, a, b, noise); if (rand() / (double)RAND_MAX < spikes) { a = rand() % 4096; b = rand() % 4096; } if (t + 16 >= ms) { z = 90; a += R(700); b += R(700); a = a < 0 ? 0 : a > 4095 ? 4095 : a; b = b < 0 ? 0 : b > 4095 ? 4095 : b; } }
    int k = p.feed(z, a, b); float X = c.x(p.x, p.y), Y = c.y(p.x, p.y); if (k == 0) { o.downs++; o.fx = X; o.fy = Y; } if (k == 2) { o.ups++; o.x = X; o.y = Y; } } return o;
}
int main() {
  srand(5); int fits = 0, n = 0, once = 0, close_ = 0, closeDown = 0, ghosts = 0; double worst = 0;
  for (int i = 0; i < 300; i++) {
    Panel q{180 + R(120), 190 + R(120), 11.3 + R(.9), 7.6 + R(.6), R(.02), i % 5 == 0}; Calib c; Press p; Calibrate k; k.start(0);
    for (int s = 0; s < 8 && k.on; s++) { int st = k.step; for (int t = 0; t < 30; t++) { int a = 0, b = 0, z = t < 25 ? 600 : 20; q.raw(Calibrate::cx(st) + 0, Calibrate::cy(st), a, b, 12); if (p.feed(z, a, b) == 2 && k.up(0, p.x, p.y, c)) fits++; } }
    for (int j = 0; j < 60; j++) { double x = 10 + rand() % 300, y = 10 + rand() % 460; Out o = press(p, c, q, x, y, 90 + rand() % 300, 25, .03); n++; once += o.downs == 1 && o.ups == 1; double d = hypot(o.x - x, o.y - y); close_ += d < 9; closeDown += hypot(o.fx - x, o.fy - y) < 9; if (o.ups == 1 && d > worst) worst = d; }
    for (int j = 0; j < 500; j++) if (p.feed(rand() % 80, rand() % 4096, rand() % 4096) >= 0) ghosts++;
  }
  printf("  %d panels, %d presses: %.1f%% counted once, %.1f%% released and %.1f%% begun within 9 pixels, worst %.0f\n", 300, n, once * 100. / n, close_ * 100. / n, closeDown * 100. / n, worst);
  check(fits == 300, "every panel can be calibrated, also a mirrored one"); check(once >= n * .99, "a press counts once"); check(close_ >= n * .98, "in the right place"); check(!ghosts, "no presses when nobody touches it");
  Calib c, was = c; float x[4] = {500, 510, 505, 500}, y[4] = {500, 505, 500, 510}, sx[4] = {28, 292, 292, 28}, sy[4] = {36, 36, 444, 444}; check(!c.fit(x, y, sx, sy, 4) && c.m[0] == was.m[0], "four presses in one spot are refused");
  float x2[4] = {500, 3600, 3600, 1900}, y2[4] = {3600, 3600, 500, 500}; check(!c.fit(x2, y2, sx, sy, 4), "one cross missed is refused");
  Calibrate k; k.start(0xFFFFFF00u); check(!k.late(100) && k.on && k.late(70000) && !k.on, "gives up after a minute, also when the clock starts over"); c.magic = 1; check(!c.good(), "a damaged file is not used");
  { Press p; int downs = 0; for (int i = 0; i < 60; i++) { double s = i / 59.; int k2 = p.feed(700, 600 + 2800 * s, 2000 + R(20)); downs += k2 == 0; } check(downs == 1 && fabs(p.x - 3400) < 200, "a drag follows the finger"); }
  puts(bad ? "FAILED" : "all passed"); return bad;
}
