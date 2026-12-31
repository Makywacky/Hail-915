// The radio's power on a weak battery. g++ -std=c++17 test/ease_test.cpp -o e && ./e
#include "../hail915/src/core/ease.h"
#include <math.h>
#include <stdio.h>
#include <initializer_list>
static int fails = 0; static void check(bool ok, const char* s) { printf("  %s  %s\n", ok ? "ok  " : "FAIL", s); fails += !ok; }
// The battery at rest gives v volts and has r ohm inside. The current of the radio at less drive is a guess
static double under(double v, double r, double watt) { double d = v * v - 4 * r * watt; return d < 0 ? 0 : (v + sqrt(d)) / 2; }
static double watts(int drive) { double a = drive <= 2 ? .2 : .2 + .45 * (drive - 2) / 15.; return a * 5.06 / .88 + .3; }
struct Run { bool off; int most, times; };
static Run run(double v, double r, bool help, int low = 3200, double cut = 3.0) {
  Ease e(low); double slow = v; uint32_t t = 1000; for (int k = 0; k < 40; k++) {                                    // 40 times: 2.9 s sending, 3 s not
    for (int i = 0; i < 2900; i++, t++) { int d = help ? e.of(17) : 17; double u = under(v, r, watts(d)); slow += (u - slow) / 500; if (slow < cut) return {true, e.most, e.times}; if (help && e.due(t)) e.sending(t, u * 1000, 17); }
    for (int i = 0; i < 3000; i++, t++) { slow += (under(v, r, .4) - slow) / 500; if (help) e.quiet(t); } } return {false, e.most, e.times}; }
int main() {
  int saved = 0, was = 0, worse = 0; for (double r : {.15, .25, .35, .45}) { double a = 0, b = 0; for (double v = 4.1; v > 3.05; v -= .01) { bool x = run(v, r, false).off, y = run(v, r, true).off; if (x && !a) a = v; if (y && !b) b = v; saved += x && !y; was += x; worse += y && !x; } printf("  %.2f ohm inside: switches off below %.2f V at rest, with the help %.2f V\n", r, a, b); }
  check(!worse, "never worse"); check(saved * 3 > was, "goes on for much longer"); check(run(4.0, .15, true).times == 0, "a good battery keeps full power"); Run w = run(3.5, .35, true); check(!w.off && w.most < 17, "a weak one gets less");
  Ease e(3200); uint32_t t = 5000; for (int i = 0; i < 100; i++, t += 10) e.sending(t, 3000, 17); int m = e.most; check(m == 2, "down to the least"); for (int i = 0; i < 300; i++, t += 1000) e.quiet(t); check(e.most == 17, "and back to full within minutes"); for (int i = 0; i < 100; i++, t += 10) e.sending(t, 3000, 2); check(e.most == 17, "nothing to take from the least");
  puts(fails ? "FAILED" : "all passed"); return fails;
}
