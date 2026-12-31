// Finds the parts of the picture that changed, as rectangles: the wire to the screen is slow, a whole picture takes 60 to 140 ms.
#pragma once
#include <stdint.h>
#include <string.h>
#include "gfx.h"
struct Patch { int x0 = 0, y0 = 0, x1 = 0, y1 = 0; };
struct Patches {
  static constexpr int STEP = 8, HEAD = 40;                // looked at in bands of 8 lines. HEAD: starting a rectangle costs about as much as 40 dots
  const uint16_t *now, *was; int y, end; Patch keep; bool have = false;
  Patches(const uint16_t* n, const uint16_t* w, int from, int to) : now(n), was(w), y(from < 0 ? 0 : from / STEP * STEP), end(to > H ? H : to) {}
  bool band(int r, Patch& p) const {
    p = {W, r, 0, r + STEP}; if (p.y1 > H) p.y1 = H; if (!was) { p.x0 = 0; p.x1 = W; return true; }
    for (int j = r; j < p.y1; j++) { const uint16_t *a = now + j * W, *b = was + j * W; if (!memcmp(a, b, W * 2)) continue; int l = 0, h = W; while (l < p.x0 && a[l] == b[l]) l++; while (h > p.x1 && a[h - 1] == b[h - 1]) h--; if (l < p.x0) p.x0 = l; if (h > p.x1) p.x1 = h; }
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
