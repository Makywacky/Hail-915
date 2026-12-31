// The clock and the sun, compared with other programs: python3 test/sun_test.py > list, then ./s < list
#include <cstdio>
#include <cstdlib>
#include "../hail915/src/core/sun.h"
int main() {
  char what; int fails = 0, n = 0; long worst = 0; long long a, b, c; double la, lo; int z;
  while (scanf(" %c", &what) == 1) { n++;
    if (what == 'S') { if (scanf("%lf %lf %lld %lld %lld", &la, &lo, &a, &b, &c) != 5) return 2; sun::Day d = sun::day(la, lo, a); if (!b) { if (!d.always) { printf("  FAIL  %f %f %lld: the sun should stay up or down\n", la, lo, a); fails++; } continue; } long e = labs((long)(d.rise - b)), f = labs((long)(d.set - c)); if (f > e) e = f; if (e > worst) worst = e; if (e > 120 || d.always) { printf("  FAIL  %f %f %lld: %ld s off\n", la, lo, a, e); fails++; } }
    else if (what == 'M') { double lit; if (scanf("%lld %lf %d", &a, &lit, &z) != 3) return 2; sun::Moon m = sun::moon(a); if (fabs(m.lit * 100 - lit) > 1 || (m.growing != !!z && lit > 1 && lit < 99)) { printf("  FAIL  the moon at %lld: %.1f%% instead of %.1f%%\n", a, m.lit * 100, lit); fails++; } }
    else { if (scanf("%d %lld %lld", &z, &a, &b) != 3) return 2; int s = sun::shift((uint32_t)a, z); sun::Local l = sun::split(a + s * 60); long long k = l.y * 100000000LL + l.m * 1000000 + l.d * 10000 + l.hour * 100 + l.minute; if (k != b) { printf("  FAIL  %s %lld: %lld instead of %lld\n", sun::ZONES[z].name, a, k, b); fails++; } } }
  printf("  %d times compared, sunrise and sunset at most %ld s off\n%s\n", n, worst, fails || n < 100 ? "FAILED" : "all passed"); return fails || n < 100;
}
