// How much the motion sensor helps the position, on simulated walks. g++ -std=c++17 -O2 test/steady_test.cpp -o s && ./s
#ifndef STEADY
#define STEADY "../hail915/src/core/steady.h"
#endif
#include STEADY
#include <stdio.h>
#include <stdlib.h>
#include <algorithm>
#include <random>
#include <vector>
static int fails = 0; static void check(bool ok, const char* s) { printf("  %s  %s\n", ok ? "ok  " : "FAIL", s); fails += !ok; }
static std::mt19937 R; static float gauss(float s) { return std::normal_distribution<float>(0, s)(R); } static float uni(float a, float b) { return std::uniform_real_distribution<float>(a, b)(R); }
static int HZ = 1;                                          // positions a second
struct World {                                              // one Hail on its way
  Steady s; uint32_t t = 1000; double x = 0, y = 0; float head, v = 0, want = 0, phase = 0, biasX, biasY, biasZ, tilt, roll, gx = 0, gy = 0, sigma = 4; bool sky = true, ride = false; float stepLen = .72f; // errors that stay for a while: of the speed, of the compass by where it points, of the steps, and a place reflected off a cliff
  float dx = 0, dy = 0, mount, bend, bendAt, lenNow = 1, jumpX = 0, jumpY = 0, jumpFor = 0; int magnet = 1, jumps = 0; double hold = 0, ox = 0, oy = 0; bool ok = false, raw = false; float rx = 0, ry = 0;
  std::vector<float> with, without; double way = 0, wayRaw = 0; float lastX = 0, lastY = 0, lastRX = 0, lastRY = 0; int lastLat = 0;
  World(int seed) { R.seed(seed); head = uni(0, 360); biasX = gauss(2); biasY = gauss(2); biasZ = gauss(2); tilt = uni(20, 90); roll = uni(-30, 30); gx = gauss(4); gy = gauss(4); stepLen = uni(.55f, .85f); mount = uni(-60, 60); bend = uni(0, 9); bendAt = uni(0, 360); }
  // the Hail goes from the pocket to the hand, or the other way
  void grip() { float to = uni(20, 90), from = tilt; for (int i = 0; i < 52; i++) { tilt += (to - from) / 52; tip = to - from; go(1 / 52.f, want, 0); } tip = 0; mount = uni(-60, 60); } float tip = 0;
  void clear() { with.clear(); without.clear(); way = wayRaw = 0; }
  void go(float seconds, float speed, float turnRate) { want = speed;
    for (int i = 0; i < seconds * 52; i++) { float dt = 1 / 52.f; t += i % 13 < 3 ? 20 : 19; float turning = turnRate; v += (want - v) * dt * 2; head += turning * dt; x += v * sinf(head * Steady::RAD) * dt; y += v * cosf(head * Steady::RAD) * dt;
      bool walk = v > .3f && !ride; if (walk) phase += v / (stepLen * lenNow) * dt; lenNow += (1 - lenNow) * dt / 30 + gauss(.07f * sqrtf(2 * dt / 30)); float p = phase * 6.2831853f, bob = walk ? .28f * sinf(p) + .1f * sinf(2 * p) : ride ? gauss(.03f) : gauss(.006f), sway = walk ? 25 * sinf(p / 2) : gauss(ride ? 1 : .8f), nod = walk ? 20 * sinf(p / 2 + 1) : gauss(.5f);
      float a = tilt * Steady::RAD, r = roll * Steady::RAD, ux = sinf(a) * cosf(r), uy = sinf(a) * sinf(r), uz = -cosf(a), w = -turning + sway;      // up, seen from the Hail
      float sx = walk ? .08f * sinf(p / 2) : 0; s.motion(t, ux * (1 + bob) + gauss(.01f) + sx, uy * (1 + bob) + gauss(.01f), uz * (1 + bob) + gauss(.01f), ux * w + nod * uz - tip * sinf(r) + biasX + gauss(.2f), uy * w + tip * cosf(r) + biasY + gauss(.2f), uz * w - nod * ux + biasZ + gauss(.2f));
      if (magnet && ++mags % 5 == 0) { bool iron = sinf(t / 7000.f) > .8f; float f = head + mount + bend * sinf((head + bendAt) * Steady::RAD) + gauss(3); while (f < 0) f += 360; while (f >= 360) f -= 360; s.compass(t, iron ? -1 : f); }
      if (i * HZ / 52 != (i - 1) * HZ / 52 || !i) fix(); } }
  int mags = 0; void fix() { if (jumps) { if (jumpFor > 0) { if ((jumpFor -= 1.f / HZ) <= 0) jumpX = jumpY = 0; } else if (uni(0, 1) < 1 / 90.f / HZ) { jumpFor = uni(5, 15); jumpX = gauss(15); jumpY = gauss(15); } } { float e = exp(-1 / 10.f / HZ), g = sigma * .03f * sqrtf(1 - e * e); dx = dx * e + gauss(g); dy = dy * e + gauss(g); } float q = exp(-1 / 50.f / HZ); gx = gx * q + gauss(sigma * sqrtf(1 - q * q)); gy = gy * q + gauss(sigma * sqrtf(1 - q * q)); rx = x + gx + jumpX + gauss(.5f); ry = y + gy + jumpY + gauss(.5f); float ve = v * sinf(head * Steady::RAD) + dx + gauss(.15f), vn = v * cosf(head * Steady::RAD) + dy + gauss(.15f), c = atan2f(ve, vn) / Steady::RAD; if (c < 0) c += 360;
    ok = s.gps(t, sky, (int32_t)lround((43.6 + ry / 111320) * 1e7), (int32_t)lround((-79.4 + rx / 111320 / cos(43.6 * .0174532925)) * 1e7), sqrtf(ve * ve + vn * vn) * 3.6f, c, sigma > 6 ? 2.5f : 1.2f);
    if (ok) { float px = (s.lon() / 1e7 + 79.4) * 111320 * cos(43.6 * .0174532925), py = (s.lat() / 1e7 - 43.6) * 111320; with.push_back(hypot(px - x, py - y)); way += hypot(px - lastX, py - lastY); lastX = px; lastY = py; } if (sky) { without.push_back(hypot(rx - x, ry - y)); wayRaw += hypot(rx - lastRX, ry - lastRY); lastRX = rx; lastRY = ry; } }
};
static float mid(std::vector<float> v, float q) { if (v.empty()) return 1e9; std::sort(v.begin(), v.end()); return v[(size_t)(q * (v.size() - 1))]; } static void add(std::vector<float>& a, const std::vector<float>& b) { a.insert(a.end(), b.begin(), b.end()); }
static void stroll(World& w, float seconds) { while (seconds > 0) { float d = uni(5, 25); w.go(d, uni(1, 1.5f), uni(0, 1) < .3f ? uni(-15, 15) : uni(-2, 2)); seconds -= d; } }
static void all() { const int N = 60; printf("--- %d a second\n", HZ); std::vector<float> a, b; double wa = 0, wb = 0;
  for (int woods = 0; woods < 2; woods++) { a.clear(); b.clear(); wa = wb = 0; for (int i = 0; i < N; i++) { World w(i + 1); w.sigma = woods ? 8 : 4; w.jumps = woods; stroll(w, 60); w.go(3, 0, 0); w.clear(); w.go(600, 0, 0); add(a, w.with); add(b, w.without); wa += w.way / N; wb += w.wayRaw / N; }
    printf("standing for 10 minutes, %s: it seems to move %.0f m with the sensor, %.0f m without. Half the time within %.1f m (%.1f), 95%% within %.1f m (%.1f)\n", woods ? "woods" : "open sky", wa, wb, mid(a, .5f), mid(b, .5f), mid(a, .95f), mid(b, .95f)); check(wa < wb / 8 && mid(a, .95f) < mid(b, .95f), "far calmer, and no worse"); }
  for (int woods = 0; woods < 2; woods++) { a.clear(); b.clear(); for (int i = 0; i < N; i++) { World w(i + 101); w.sigma = woods ? 8 : 4; w.jumps = woods; stroll(w, 90); w.clear(); stroll(w, 600); add(a, w.with); add(b, w.without); } printf("walking, %s: half the time within %.1f m (without %.1f), 95%% within %.1f m (%.1f)\n", woods ? "woods" : "open sky", mid(a, .5f), mid(b, .5f), mid(a, .95f), mid(b, .95f)); check(mid(a, .5f) < mid(b, .5f) * 1.05f && mid(a, .95f) < mid(b, .95f) * 1.05f, "no worse than GPS alone"); }
  for (int kind = 0; kind < 3; kind++) for (int gap : {20, 60, 110, 280}) { if (gap > 200 && kind != 1) continue; a.clear(); b.clear(); int kept = 0; for (int i = 0; i < N; i++) { World w(i + 201); w.magnet = kind > 0; stroll(w, 240); w.sky = false; float fx = w.x, fy = w.y; w.clear(); if (kind == 2) { w.go(5, 1.2f, 0); w.grip(); } stroll(w, gap - 12); w.fix(); if (w.ok) { kept++; a.push_back(w.with.back()); b.push_back(hypot(w.x - fx, w.y - fy)); } } printf("GPS gone for about %d s while walking%s: a position in %d of %d, half within %.0f m, 95%% within %.0f m. Without it the last place is %.0f m away\n", gap, kind == 0 ? ", no compass" : kind == 1 ? ", with compass" : ", with compass, taken out of the pocket meanwhile", kept, N, mid(a, .5f), mid(a, .95f), mid(b, .5f)); check(kept > N * 8 / 10 && mid(a, .5f) < mid(b, .5f) / 2, "better than the last place"); }
  { a.clear(); int lateN = 0; for (int i = 0; i < N; i++) { World w(i + 301); w.go(60, 0, 0); w.ride = true; w.go(20, 15, 0); w.clear(); w.go(120, 15, 3); add(a, w.with); add(b, w.without); w.sky = false; w.go(5, 15, 0); lateN += w.ok; } printf("in a car: 95%% within %.1f m, and %d of %d guesses without GPS\n", mid(a, .95f), lateN, N); check(mid(a, .95f) < 12 && !lateN, "a car is GPS alone"); }
  { a.clear(); int n = 0; for (int i = 0; i < N; i++) { World w(i + 401); w.go(60, 0, 0); w.ride = true; w.go(120, 1.0f, 1); w.clear(); w.go(60, 1.0f, 1); add(a, w.with); n++; } printf("drifting slowly in a boat, without steps: 95%% within %.1f m\n", mid(a, .95f)); check(mid(a, .95f) < 45, "it follows, if late"); }
  }
int main() { all(); HZ = 10; all(); puts(fails ? "FAILED" : "all passed"); return fails; }
