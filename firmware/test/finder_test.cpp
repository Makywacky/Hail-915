// Looking for a friend, on a simulated field. g++ -std=c++17 -O2 test/finder_test.cpp -o f && ./f
#include "../hail915/src/core/finder.h"
#include <stdio.h>
#include <algorithm>
#include <random>
#include <vector>
static int fails = 0; static void check(bool ok, const char* s) { printf("  %s  %s\n", ok ? "ok  " : "FAIL", s); fails += !ok; }
static std::mt19937 R; static float gauss(float s) { return std::normal_distribution<float>(0, s)(R); } static float uni(float a, float b) { return std::uniform_real_distribution<float>(a, b)(R); }
// 1 mW-like answer over ground: falls with the distance, every channel a bit different, and weaker when the body is in the way
static float power(float d, float off) { return -38 - 28 * log10f(std::max(d, 1.f)) - 5 * (1 - cosf(off * Finder::RAD)) + gauss(4); }
static float q(std::vector<float> v, float p) { std::sort(v.begin(), v.end()); return v[(size_t)(p * (v.size() - 1))]; }
int main() {
  { Finder f; float b0 = 1e9; int h0 = 0; bool ok = true; for (float n = 0; n <= 1; n += .1f) { f.near = n; ok &= f.every() < b0 && f.hz() > h0; b0 = f.every(); h0 = f.hz(); } f.near = 0; int a = f.every(); f.near = 1; printf("beeps from every %d ms to every %u ms\n", a, f.every()); check(ok && a == 1200 && f.every() >= 95, "always faster and higher when closer"); }
  std::vector<float> e; int none = 0; for (int i = 0; i < 200; i++) { R.seed(i + 1); Finder f; float d = uni(5, 30), to = uni(0, 360), look = uni(0, 360); uint32_t t = 1000; for (int k = 0; k < 14; k++) { look += 360 / 13.f; t += 2300; f.heard(t, power(d, to - look), true, fmodf(look + 360, 360)); } float w; if (!f.strongest(t, w)) { none++; continue; } float x = fabsf(w - to); e.push_back(x > 180 ? 360 - x : x); }
  printf("turning round once in half a minute: a direction in %d of 200, half within %.0f degrees, 90%% within %.0f\n", 200 - none, q(e, .5f), q(e, .9f)); check(none < 40 && q(e, .9f) < 50, "the signal shows the way");
  // from 800 m to the friend: GPS, then radio alone, GPS off by some metres
  { std::vector<float> end, rise; int wrong = 0, steps = 0; for (int i = 0; i < 100; i++) { R.seed(i + 500); Finder f; float d = 800, gx = gauss(6), gy = gauss(6), head = uni(0, 360); uint32_t t = 1000, ping = 0, pos = 0; float last = 0; while (d > 2) { t += 200; d -= .28f; if (t - ping > 2300) { ping = t; if (d < 500) f.heard(t, power(d, 0), true, head); } if (t - pos > 8000) { pos = t; f.place(t, hypotf(d + gx, gy), head); } f.tick(t); if (t % 20000 < 200) { steps++; wrong += f.near < last - .05f; last = f.near; } } end.push_back(f.near); }
    printf("walking up to a friend from 800 m: at the end the scale shows %.0f%% (worst tenth %.0f%%), and it went back in %d of %d looks\n", q(end, .5f) * 100, q(end, .1f) * 100, wrong, steps); check(q(end, .1f) > .78f && wrong < steps / 12, "it rises all the way"); }
  puts(fails ? "FAILED" : "all passed"); return fails;
}
