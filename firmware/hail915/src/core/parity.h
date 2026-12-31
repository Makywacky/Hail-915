// The spare copies of a text. The first copy is the text itself. Every further one is as long, but holds different, calculated bytes:
// any stretches that came in whole, from whichever copy, are enough to work out the text once they are as many as one copy has.
// The radio chip codes 5 bytes at a time, so damage comes in stretches of 5. Each of the 5 bytes belongs to a row of its own, and the rows
// are damaged in the same places. That shows where the damage is, up to about 5 wrong stretches for every 6 spare ones (Reed-Solomon, interleaved).
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
namespace parity {
constexpr int PARTS = 4, ROWS = 5, MAX_STRETCH = 45, HELD = 4; constexpr size_t MAX_BYTES = 224;     // 4 parts x 45 stretches: every one its own point among 255
struct Field { uint8_t e[510], l[256]; Field() { int x = 1; for (int i = 0; i < 255; i++) { e[i] = e[i + 255] = x; l[x] = i; x <<= 1; if (x & 256) x ^= 0x11D; } l[0] = 0; } };
inline const Field& field() { static Field f; return f; }
inline uint8_t mul(uint8_t a, uint8_t b) { const Field& f = field(); return a && b ? f.e[f.l[a] + f.l[b]] : 0; }
inline uint8_t inv(uint8_t a) { const Field& f = field(); return f.e[255 - f.l[a]]; }
inline uint8_t point(int part, int stretch) { return 1 + part * MAX_STRETCH + stretch; }
// The stretches begin in the middle of a byte. What comes before them (3 half bytes) and the very last half byte are not covered.
inline int covered(size_t n) { return (int)n - 2; }
inline uint8_t get(const uint8_t* p, int i) { return p[1 + i] >> 4 | p[2 + i] << 4; }
inline void set(uint8_t* p, int i, uint8_t v) { p[1 + i] = (p[1 + i] & 15) | v << 4; p[2 + i] = (p[2 + i] & 0xF0) | v >> 4; }
// The value at point x of the curve through k known points
inline void weights(const uint8_t* xs, int k, uint8_t x, uint8_t* w) {
  for (int i = 0; i < k; i++) { uint8_t a = 1, b = 1; for (int j = 0; j < k; j++) if (j != i) { a = mul(a, x ^ xs[j]); b = mul(b, xs[i] ^ xs[j]); } w[i] = mul(a, inv(b)); }
}
// text: n bytes. out gets part 1 to 3 of it, the uncovered bits are the same as in the text
inline void make(const uint8_t* text, size_t n, int part, uint8_t* out) {
  memcpy(out, text, n); int m = covered(n), most = (m + ROWS - 1) / ROWS; uint8_t xs[MAX_STRETCH], w[MAX_STRETCH]; int was = 0;
  for (int j = 0; j < most; j++) xs[j] = point(0, j);
  for (int s = 0; s < most; s++) { was = 0; for (int r = 0; r < ROWS && s * ROWS + r < m; r++) { int k = (m - r + ROWS - 1) / ROWS; if (k != was) weights(xs, was = k, point(part, s), w); uint8_t v = 0; for (int j = 0; j < k; j++) v ^= mul(w[j], get(text, j * ROWS + r)); set(out, s * ROWS + r, v); } }
}
struct Copy { const uint8_t* d; int part; };
// Works out the text from damaged copies. The caller has to check the result: it can be wrong.
inline bool solve(const Copy* c, int copies, size_t n, uint8_t* text) {
  int m = covered(n), most = (m + ROWS - 1) / ROWS; if (n > MAX_BYTES || m < 1) return false;
  struct Spot { uint8_t x, stretch, copy; }; static Spot spot[PARTS * MAX_STRETCH]; int spots = 0;
  for (int i = 0; i < copies; i++) { bool again = false; for (int k = 0; k < i; k++) again |= c[k].part == c[i].part; if (again) continue;
    for (int s = 0; s < most; s++) { bool same = true; for (int k = i + 1; k < copies; k++) if (c[k].part == c[i].part) for (int b = s * ROWS; b < m && b < (s + 1) * ROWS; b++) same &= get(c[i].d, b) == get(c[k].d, b); if (same) spot[spots++] = {point(c[i].part, s), (uint8_t)s, (uint8_t)i}; } }
  int have[ROWS], spare[ROWS], top = 0; auto in = [&](const Spot& s, int r) { return s.stretch * ROWS + r < m; };
  for (int r = 0; r < ROWS; r++) { have[r] = 0; for (int i = 0; i < spots; i++) have[r] += in(spot[i], r); int k = (m - r + ROWS - 1) / ROWS; spare[r] = have[r] - k; if (spare[r] < 0) return false; if (spare[r] > top) top = spare[r]; }
  auto lines = [&](int e) { int k = 0; for (int r = 0; r < ROWS; r++) if (spare[r] > e) k += spare[r] - e; return k; };
  int E = 0; while (E < top && lines(E + 1) >= E + 1) E++;
  static uint8_t syn[ROWS][PARTS * MAX_STRETCH]; bool clean = true;
  for (int i = 0; i < spots && top; i++) for (int full = 0; full < 2; full++) {        // the last stretch can be shorter, so there are two kinds of rows
    uint8_t u = 0; for (int r = 0; r < ROWS; r++) { if (!i) memset(syn[r], 0, full ? 0 : top); if ((r < m - (most - 1) * ROWS) != full || !in(spot[i], r)) continue;
      if (!u) { u = 1; for (int j = 0; j < spots; j++) if (j != i && in(spot[j], r)) u = mul(u, spot[i].x ^ spot[j].x); u = inv(u); }
      uint8_t v = mul(u, get(c[spot[i].copy].d, spot[i].stretch * ROWS + r)); for (int t = 0; v && t < spare[r]; t++) { syn[r][t] ^= v; v = mul(v, spot[i].x); } } }
  for (int r = 0; r < ROWS; r++) for (int t = 0; t < spare[r]; t++) clean &= !syn[r][t];
  uint8_t where[PARTS * MAX_STRETCH + 1]; int wrong = 0;
  if (!clean) {
    if (!E) return false; int L = lines(E), W = E + 1; constexpr size_t ROOM = 14000; static uint8_t* a = (uint8_t*)malloc(ROOM); if (!a || (size_t)L * W > ROOM) return false;      // so large that it goes to the external memory: Bluetooth and Wi-Fi need the internal one
    int l = 0;
    for (int r = 0; r < ROWS; r++) for (int t = 0; t < spare[r] - E; t++, l++) for (int j = 0; j < W; j++) a[l * W + j] = syn[r][t + j];
    int e = 0; for (; e < W; e++) { int p = e; while (p < L && !a[p * W + e]) p++; if (p >= L) break; if (p != e) for (int j = e; j < W; j++) { uint8_t t = a[p * W + j]; a[p * W + j] = a[e * W + j]; a[e * W + j] = t; }
      uint8_t q = inv(a[e * W + e]); for (int j = e; j < W; j++) a[e * W + j] = mul(q, a[e * W + j]); for (int i = e + 1; i < L; i++) if (uint8_t f = a[i * W + e]) for (int j = e; j < W; j++) a[i * W + j] ^= mul(f, a[e * W + j]); }
    if (e >= W || !e) return false;
    where[e] = 1; for (int i = e - 1; i >= 0; i--) { uint8_t v = a[i * W + e]; for (int j = i + 1; j < e; j++) v ^= mul(a[i * W + j], where[j]); where[i] = v; } wrong = e;
  }
  int left = 0, found = 0; for (int i = 0; i < spots; i++) { uint8_t v = 0; for (int j = wrong; j >= 0 && wrong; j--) v = mul(v, spot[i].x) ^ where[j]; if (wrong && !v) found++; else spot[left++] = spot[i]; }
  if (found != wrong) return false;
  memcpy(text, c[copies - 1].d, n); static uint8_t w[MAX_STRETCH]; uint8_t xs[MAX_STRETCH]; int use[MAX_STRETCH];
  for (int s = 0; s < most; s++) { int was = -1; for (int r = 0; r < ROWS && s * ROWS + r < m; r++) {
    int k = (m - r + ROWS - 1) / ROWS, got = 0, own = -1; for (int i = 0; i < left && own < 0; i++) if (spot[i].x == point(0, s)) own = i; if (own >= 0) { set(text, s * ROWS + r, get(c[spot[own].copy].d, s * ROWS + r)); continue; }
    if (k != was) { for (int i = 0; i < left && got < k; i++) if (in(spot[i], r)) { xs[got] = spot[i].x; use[got++] = i; } if (got < k) return false; weights(xs, was = k, point(0, s), w); }
    uint8_t v = 0; for (int j = 0; j < k; j++) v ^= mul(w[j], get(c[spot[use[j]].copy].d, spot[use[j]].stretch * ROWS + r)); set(text, s * ROWS + r, v); } }
  return true;
}
}  // namespace parity
