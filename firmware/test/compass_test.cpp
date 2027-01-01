// The compass on simulated turns and walks. g++ -std=c++17 -O2 test/compass_test.cpp -o c && ./c
#include "../hail915/src/core/compass.h"
#include <stdio.h>
#include <algorithm>
#include <random>
#include <vector>
static int fails = 0; static void check(bool ok, const char* s) { printf("  %s  %s\n", ok ? "ok  " : "FAIL", s); fails += !ok; }
static std::mt19937 R; static float gauss(float s) { return std::normal_distribution<float>(0, s)(R); } static float uni(float a, float b) { return std::uniform_real_distribution<float>(a, b)(R); }
typedef double V3[3]; static void cross(const double* a, const double* b, double* o) { o[0] = a[1] * b[2] - a[2] * b[1]; o[1] = a[2] * b[0] - a[0] * b[2]; o[2] = a[0] * b[1] - a[1] * b[0]; }
struct World {      // north, east and down as the Hail sees them
  Steady s; Compass c; uint32_t t = 1000; V3 N, E, D; float bias[3], off[3], soft[3][3], noise = .004f; wmm::Field f = wmm::at(43.65, -79.38, 2027); double extra[3] = {0}; int k = 0; bool calm = true; float bob = 0, phase = 0;
  World(int seed, float pull) { R.seed(seed); for (int i = 0; i < 3; i++) { bias[i] = gauss(1.5f); off[i] = gauss(pull); for (int j = 0; j < 3; j++) soft[i][j] = (i == j) + gauss(.05f); } for (int i = 0; i < 3; i++) for (int j = 0; j < i; j++) soft[i][j] = soft[j][i]; pose(uni(0, 360), 30); c.where(43.65, -79.38, 2027); }
  // looking to a (true degrees), leaned back from upright by 90 - tilt: 0 flat, 90 upright
  int wrong = 0;                                           // the chip sits on the board in another way than we think
  void pose(float a, float tilt) { double r = a * .0174532925, q = tilt * .0174532925; double top[3] = {cos(r) * cos(q), sin(r) * cos(q), -sin(q)}, back[3] = {cos(r) * sin(q), sin(r) * sin(q), cos(q)}, right[3]; cross(back, top, right); double* w[3] = {top, right, back}; for (int i = 0; i < 3; i++) { N[i] = w[i][0]; E[i] = w[i][1]; D[i] = w[i][2]; } }
  void step(float wx, float wy, float wz) { const double dt = 1 / 52.; double w[3] = {wx * .0174532925 * dt, wy * .0174532925 * dt, wz * .0174532925 * dt}; for (double* v : {N, E, D}) { double o[3]; cross(w, v, o); double l = 0; for (int i = 0; i < 3; i++) { v[i] -= o[i]; l += v[i] * v[i]; } l = sqrt(l); for (int i = 0; i < 3; i++) v[i] /= l; }
    t += k % 13 < 3 ? 20 : 19; float g[3], a[3]; for (int i = 0; i < 3; i++) { g[i] = (i == 0 ? wx : i == 1 ? wy : wz) + bias[i] + gauss(.15f); a[i] = -D[i] * (1 + bob * sinf(phase)) + gauss(.006f); } phase += 6.2831853f * 1.9f / 52; s.motion(t, a[0], a[1], a[2], g[0], g[1], g[2]); c.motion(t, g[0], g[1], g[2], s);
    if (++k % 3 == 0) { double ea = f.east * .0174532925, di = f.dip * .0174532925, b[3]; float r[3]; for (int i = 0; i < 3; i++) b[i] = f.gauss * (cos(di) * (cos(ea) * N[i] + sin(ea) * E[i]) + sin(di) * D[i]) + extra[i]; for (int i = 0; i < 3; i++) r[i] = soft[i][0] * b[0] + soft[i][1] * b[1] + soft[i][2] * b[2] + off[i] + gauss(noise); if (wrong) { float q[3] = {wrong & 1 ? -r[0] : r[0], wrong & 2 ? -r[1] : r[1], wrong & 4 ? -r[2] : r[2]}; if (wrong & 8) std::swap(q[0], q[1]); memcpy(r, q, sizeof r); } c.field(t, r, calm, s); } }
  float truth() { return atan2(E[0] + E[2], N[0] + N[2]) / .0174532925; }
  float err() { float a = c.facing(t, s); return a < 0 ? 999 : fabsf(Steady::turn(a - truth())); }
  float learn(bool lazy) { c.begin(); for (int i = 0; i < 400; i++) step(0, 0, 0); float sec = 0, x = 0, y = 0, z = 0; while (c.turning && sec < 90) { if (k % 40 == 0) { x = uni(-200, 200); y = uni(-200, 200); z = uni(-120, 120); if (lazy) x *= .15f; } step(x, y, z); sec += 1 / 52.f; } return sec; }
  void hold(float a, float tilt, float seconds) { pose(a, tilt); c.have = false; s.up = false; for (int i = 0; i < seconds * 52; i++) step(0, 0, 0); }
};
static float q(std::vector<float> v, float p) { std::sort(v.begin(), v.end()); return v[(size_t)(p * (v.size() - 1))]; }
int main() { const int N = 60; std::vector<float> e, w; int bad = 0;
  for (float pull : {.3f, 2.f}) { e.clear(); w.clear(); bad = 0; for (int i = 0; i < N; i++) { World o(i + 1, pull); float sec = o.learn(false); if (!o.c.own.ok()) { bad++; continue; } w.push_back(sec); for (int k = 0; k < 8; k++) { o.hold(uni(0, 360), uni(0, 90), 4); e.push_back(o.err()); } }
    printf("magnets of the Hail of about %.1f gauss: learned %d of %d, typically in %.0f s. Half within %.1f degrees, 95%% within %.1f\n", pull, N - bad, N, q(w, .5f), q(e, .5f), q(e, .95f)); check(!bad && q(e, .95f) < 8, "it knows where you look"); }
  { e.clear(); w.clear(); for (int i = 0; i < N; i++) { World o(i + 101, .5f); o.learn(false); o.hold(uni(0, 360), 45, 4); for (int k = 0; k < 20; k++) { float r = uni(-180, 180); for (int j = 0; j < 26; j++) o.step(-o.D[0] * r * -1, -o.D[1] * r * -1, -o.D[2] * r * -1); e.push_back(o.err()); } } printf("turning round fast, 20 half-second turns: 95%% within %.1f degrees\n", q(e, .95f)); check(q(e, .95f) < 8, "it keeps up"); }
  { e.clear(); for (int i = 0; i < N; i++) { World o(i + 201, .5f); o.learn(false); o.hold(uni(0, 360), 45, 4); o.bob = .25f; for (int k = 0; k < 30; k++) { for (int j = 0; j < 52; j++) { float p = o.phase / 2; o.step(18 * sinf(p), 20 * sinf(p + 1), 15 * cosf(p)); } e.push_back(o.err()); } } printf("walking: 95%% within %.1f degrees\n", q(e, .95f)); check(q(e, .95f) < 12, "it stays useful"); }
  { e.clear(); int odd = 0; for (int i = 0; i < N; i++) { World o(i + 301, .5f); o.learn(false); o.hold(uni(0, 360), 45, 30); o.extra[0] = .3; o.extra[1] = -.2; for (int j = 0; j < 52 * 15; j++) o.step(0, 0, 0); odd += o.c.odd; e.push_back(o.err()); } printf("beside a magnet for 15 s: noticed %d of %d, 95%% within %.1f degrees\n", odd, N, q(e, .95f)); check(odd >= N * .9 && q(e, .9f) < 8, "it is not fooled by a strong one"); }
  { e.clear(); for (int i = 1; i < 16; i++) { World o(i + 401, .5f); o.wrong = i; o.learn(false); for (int k = 0; k < 4; k++) { o.hold(uni(0, 360), uni(0, 90), 4); e.push_back(o.err()); } } printf("with the axes of the chip mixed up in 15 ways: 95%% within %.1f degrees\n", q(e, .95f)); check(q(e, .95f) < 9, "it finds out by itself"); }
  puts(fails ? "FAILED" : "all passed"); return fails; }
