// Finds the parts of the picture that changed, as rectangles: the wire to the screen is slow, a whole picture takes 60 to 140 ms.
#pragma once
#include <stdint.h>
#include <string.h>
#include "gfx.h"
struct Patch { int x0 = 0, y0 = 0, x1 = 0, y1 = 0; };
struct Patches {
  static constexpr int STEP = 8, HEAD = 40;                // looked at in bands of 8 lines. HEAD: starting a rectangle costs about as much as 40 dots
  const uint16_t *now, *was; int a = 0, b = 0, v = 0; int y, end;      // a, b, v: see Mirror
  int row(int j) const { return j < a || j >= b ? j : a + (j - a + v) % (b - a); } Patch keep; bool have = false;
  Patches(const uint16_t* n, const uint16_t* w, int from, int to) : now(n), was(w), y(from < 0 ? 0 : from / STEP * STEP), end(to > H ? H : to) {}
  bool band(int r, Patch& p) const {
    p = {W, r, 0, r + STEP}; if (p.y1 > H) p.y1 = H; if (!was) { p.x0 = 0; p.x1 = W; return true; }
    for (int j = r; j < p.y1; j++) { const uint16_t *a = now + j * W, *b = was + row(j) * W; if (!memcmp(a, b, W * 2)) continue; int l = 0, h = W; while (l < p.x0 && a[l] == b[l]) l++; while (h > p.x1 && a[h - 1] == b[h - 1]) h--; if (l < p.x0) p.x0 = l; if (h > p.x1) p.x1 = h; }
    return p.x1 > p.x0;
  }
  bool next(Patch& out) {
    Patch p; if (have) { out = keep; have = false; } else { for (;; y += STEP) { if (y >= end) return false; if (band(y, p)) break; } out = p; y += STEP; }
    for (; y < end; y += STEP) {
      if (!band(y, p)) { y += STEP; return true; } Patch u = {p.x0 < out.x0 ? p.x0 : out.x0, out.y0, p.x1 > out.x1 ? p.x1 : out.x1, p.y1};
      auto size = [](const Patch& q) { return (q.x1 - q.x0) * (q.y1 - q.y0); }; if (size(u) > size(out) + size(p) + HEAD) { keep = p; have = true; y += STEP; return true; } out = u;
    }
    return true;
  }
};
// A list that moves: the lines from a to b went up by this many. fresh: another page than before
struct Roll { int a = 0, b = 0, by = 0; bool fresh = false; };
// What the panel has in its memory. Between the lines a and b the panel can begin at any line of that memory, so a list moves without sending it again:
// only the lines that come into view go over the wire. The panel needs send(first column, last column + 1, line of its memory, dots, how many lines), part(a, b) and begin(line).
struct Mirror {
  uint16_t* mem = nullptr; bool all = true; int a = 0, b = H, v = 0;
  template <class T> void show(T& panel, const uint16_t* px, int from, int to, const Roll& r) {
    if (r.fresh && v) { v = 0; panel.begin(a); from = 0; to = H; }
    if (r.by && mem && !all && r.b - r.a > 16 && r.b - r.a > abs_(r.by)) {
      if (r.a != a || r.b != b) { if (v) { from = 0; to = H; } a = r.a; b = r.b; v = 0; panel.part(a, b); }
      int n = b - a; v = ((v + r.by) % n + n) % n; panel.begin(a + v); if (from > a) from = a; if (to < b) to = b;
    }
    if (all || !mem) { from = 0; to = H; } Patches f(px, all ? nullptr : mem, from, to); f.a = a; f.b = b; f.v = v; Patch q;
    while (f.next(q)) for (int j = q.y0; j < q.y1;) {      // cut where the memory goes round
      int m = f.row(j), k = 1; while (j + k < q.y1 && f.row(j + k) == m + k) k++;
      if (mem) for (int i = 0; i < k; i++) memcpy(mem + (m + i) * W + q.x0, px + (j + i) * W + q.x0, (q.x1 - q.x0) * 2); panel.send(q.x0, q.x1, m, px + j * W + q.x0, k); j += k; }
    all = false;
  }
  static int abs_(int i) { return i < 0 ? -i : i; }
};
