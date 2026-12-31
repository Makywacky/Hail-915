// The calculated copies of a text, see core/parity.h
// g++ -std=c++17 -O2 test/parity_test.cpp -o p && ./p [random number]
#include "../hail915/src/core/parity.h"
#include <stdio.h>
#include <stdlib.h>
#include <initializer_list>
using namespace parity;
static uint32_t seed_ = 5; static uint32_t rnd() { seed_ ^= seed_ << 13; seed_ ^= seed_ >> 17; seed_ ^= seed_ << 5; return seed_; }
static int fails = 0; static void check(bool c, const char* s) { printf("  %s  %s\n", c ? "ok  " : "FAIL", s); fails += !c; }
// how many of 100 texts come out of these parts, when each stretch is spoiled with this chance
static int works(size_t n, int percent, const int* parts, int copies) {
  int good = 0; for (int t = 0; t < 100; t++) {
    uint8_t x[MAX_BYTES], d[8][MAX_BYTES], o[MAX_BYTES]; for (size_t i = 0; i < n; i++) x[i] = rnd() >> 9; Copy c[8]; int m = covered(n);
    for (int k = 0; k < copies; k++) { if (parts[k]) make(x, n, parts[k], d[k]); else memcpy(d[k], x, n); for (int s = 0; s * ROWS < m; s++) if ((int)(rnd() % 100) < percent) for (int b = s * ROWS; b < m && b < (s + 1) * ROWS; b++) set(d[k], b, rnd() >> 9); c[k] = {d[k], parts[k]}; }
    bool ok = solve(c, copies, n, o); for (int i = 0; i < m && ok; i++) ok = get(o, i) == get(x, i); good += ok; }
  return good;
}
int main(int argc, char** argv) {
  if (argc > 1) seed_ = atoi(argv[1]) * 7919 + 1; const int one[] = {0}, two[] = {0, 1}, spare[] = {2}, late[] = {3, 1}, all[] = {0, 1, 2, 3}, again[] = {2, 2, 3};
  bool whole = true, alone = true, some = true, mixed = true, much = true, same = true;
  for (size_t n : {7, 20, 24, 45, 60, 81, 134, 224}) { whole &= works(n, 0, one, 1) == 100; alone &= works(n, 0, spare, 1) == 100; if (n >= 45) { some &= works(n, 15, two, 2) >= 90; mixed &= works(n, 15, late, 2) >= 90; much &= works(n, 40, all, 4) >= 90; same &= works(n, 15, again, 3) >= 90; } }
  check(whole, "an undamaged copy comes out as it went in"); check(alone, "a calculated copy on its own gives the text"); check(some, "two copies with 15% damage"); check(mixed, "two calculated copies with 15% damage, not the text itself"); check(much, "four copies with 40% damage"); check(same, "the same part twice and another one, 15% damage");
  bool safe = true; for (int t = 0; t < 3000; t++) { uint8_t d[6][MAX_BYTES], o[MAX_BYTES]; Copy c[6]; int k = 1 + rnd() % 6; size_t n = rnd() % (MAX_BYTES + 1); for (int i = 0; i < k; i++) { for (uint8_t& b : d[i]) b = rnd() >> 9; c[i] = {d[i], (int)(rnd() % PARTS)}; } solve(c, k, n, o); safe &= n > 2 || !solve(c, k, n, o); } check(safe, "pure noise of any length does no harm");
  puts(fails ? "FAILED" : "all passed"); return fails != 0;
}
