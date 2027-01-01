// When does the screen light up by itself? g++ -std=c++17 test/motion_test.cpp -o m && ./m
#include "../hail915/src/core/motion.h"
#include <stdio.h>
#include <stdlib.h>
static int fails = 0; static void check(bool ok, const char* s) { printf("  %s  %s\n", ok ? "ok  " : "FAIL", s); fails += !ok; }
struct Run { Lift l; uint32_t t = 1000; int lit = 0; static float n(float a) { return a * (rand() % 2001 - 1000) / 1000.f; }
  // tilt: degrees the top is raised from lying flat on the back, side: degrees to the side, shake in g
  void hold(float tilt, float side, float shake, int ms) { for (int k = 0; k < ms / 80; k++) { t += 80; float a = tilt * .0174533f, s = side * .0174533f; lit += l.feed(t, sinf(a) * cosf(s) + n(shake), sinf(a) * sinf(s) + n(shake), -cosf(a) + n(shake)); } }
  void turn(float a, float b, int ms) { for (int k = 0; k < ms / 80; k++) { t += 80; float x = (a + (b - a) * k / (ms / 80)) * .0174533f; lit += l.feed(t, sinf(x) + n(.1f), n(.1f), -cosf(x) + n(.1f)); } } };
int main() { int good = 0, bad = 0, n = 500;
  for (int i = 0; i < n; i++) { Run r; r.hold(0, 0, .01f, 3000); r.turn(0, 45, 500); r.hold(35 + rand() % 25, rand() % 20 - 10, .03f, 1500); good += r.lit == 1; } check(good == n, "picked up from a table: once, every time");
  good = 0; for (int i = 0; i < n; i++) { Run r; r.hold(90, 0, .3f, 3000); r.turn(90, 50, 400); r.hold(50, 0, .03f, 1500); good += r.lit == 1; } check(good == n, "taken out of a pocket");
  good = 0; for (int i = 0; i < n; i++) { Run r; r.hold(180, 0, .01f, 3000); r.turn(180, 50, 500); r.hold(50, 0, .03f, 1500); good += r.lit == 1; } check(good == n, "lying on its face");
  for (int i = 0; i < n; i++) { Run r; r.hold(80 + rand() % 30, rand() % 60 - 30, .3f, 20000); bad += r.lit; } printf("        walking 10,000 s with it in a pocket: lit %d times\n", bad); check(bad < 5, "walking with it in a pocket");
  bad = 0; { Run r; r.hold(0, 0, .01f, 3600000); bad = r.lit; } check(!bad, "an hour on a table");
  { Run r; r.hold(45, 0, .03f, 5000); int k = r.lit; r.hold(45, 0, .03f, 600000); check(k == 0 && r.lit == 0, "held still since it was switched on: nothing new"); }
  { Run r; r.t = 0xFFFFF000u; r.hold(0, 0, .01f, 3000); r.turn(0, 45, 500); r.hold(45, 0, .03f, 1500); check(r.lit == 1, "also when the clock starts over"); }
  puts(fails ? "FAILED" : "all passed"); return fails; }
