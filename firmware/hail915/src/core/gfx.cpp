#include "gfx.h"
#include "typefaces.h"
#include <math.h>
void Gfx::dot(int x, int y, uint16_t c, int a) {
  if (x < cx0 || y < cy0 || x >= cx1 || y >= cy1 || a <= 0) return;
  uint16_t& d = px[y * W + x]; if (a >= 16) { d = c; return; }
  uint32_t D = (d | (uint32_t)d << 16) & 0x07E0F81F, C = (c | (uint32_t)c << 16) & 0x07E0F81F; D = (D + (((C - D) * (a * 2)) >> 5)) & 0x07E0F81F; d = D | D >> 16;
}
void Gfx::rect(int x, int y, int w, int h, uint16_t c) {
  int x1 = x + w, y1 = y + h; if (x < cx0) x = cx0; if (y < cy0) y = cy0; if (x1 > cx1) x1 = cx1; if (y1 > cy1) y1 = cy1;
  for (; y < y1; y++) for (int i = x; i < x1; i++) px[y * W + i] = c;
}
static int cover(float d) { return d <= 0 ? 0 : d >= 1 ? 16 : (int)(d * 16 + .5f); }
void Gfx::round(int x, int y, int w, int h, int r, uint16_t c) {
  if (r > w / 2) r = w / 2; if (r > h / 2) r = h / 2;
  rect(x, y + r, w, h - 2 * r, c); rect(x + r, y, w - 2 * r, r, c); rect(x + r, y + h - r, w - 2 * r, r, c);
  for (int j = 0; j < r; j++) for (int i = 0; i < r; i++) { float a = r - i - .5f, b = r - j - .5f; int v = cover(r + .5f - sqrtf(a * a + b * b)); if (!v) continue;
    dot(x + i, y + j, c, v); dot(x + w - 1 - i, y + j, c, v); dot(x + i, y + h - 1 - j, c, v); dot(x + w - 1 - i, y + h - 1 - j, c, v); }
}
void Gfx::disc(float x, float y, float r, uint16_t c) {
  for (int j = (int)floorf(y - r - 1); j <= y + r + 1; j++) for (int i = (int)floorf(x - r - 1); i <= x + r + 1; i++) { float a = i + .5f - x, b = j + .5f - y; dot(i, j, c, cover(r + .5f - sqrtf(a * a + b * b))); }
}
void Gfx::line(float x0, float y0, float x1, float y1, float w, uint16_t c) {
  float dx = x1 - x0, dy = y1 - y0, l = dx * dx + dy * dy; int ax = (int)fminf(x0, x1) - 3, bx = (int)fmaxf(x0, x1) + 3, ay = (int)fminf(y0, y1) - 3, by = (int)fmaxf(y0, y1) + 3;
  for (int j = ay; j <= by; j++) for (int i = ax; i <= bx; i++) { float px_ = i + .5f - x0, py = j + .5f - y0, t = l > 0 ? (px_ * dx + py * dy) / l : 0; t = t < 0 ? 0 : t > 1 ? 1 : t; float a = px_ - t * dx, b = py - t * dy; dot(i, j, c, cover(w / 2 + .5f - sqrtf(a * a + b * b))); }
}
int nextChar(const char*& s) {
  uint8_t c = *s; if (!c) return -1; s++; int u = c;
  if (c >= 0xF0) u = '?'; else if (c >= 0xE0) u = '?'; else if (c >= 0xC0) u = (c & 31) << 6 | (*s & 63); else if (c >= 0x80) u = '?';
  while (((uint8_t)*s & 0xC0) == 0x80) s++;
  if (u >= 32 && u < 127) return u - 32; if (u >= 160 && u < 256) return u - 160 + 95; return '?' - 32;
}
int widthOf(const char* s, const Font& f, int n) { int w = 0; const char* e = s; for (int g; (int)(e - s) < n && (g = nextChar(e)) >= 0;) w += f.g[g].adv; return w; }
int Gfx::text(int x, int y, const char* s, const Font& f, uint16_t c, int maxw) {
  int end = x + maxw; bool cut = maxw < 9999 && widthOf(s, f) > maxw; if (cut) end -= 3 * f.g['.' - 32].adv;
  for (int g;;) {
    g = nextChar(s); if (g < 0) break;
    if (cut && x + f.g[g].adv > end) { cut = false; end = 9999; s = "..."; continue; }
    const Glyph& q = f.g[g]; const uint8_t* b = f.bits + q.at; int gx = x + q.x, gy = y + f.base - q.y, k = 0;
    for (int j = 0; j < q.h; j++) for (int i = 0; i < q.w; i++, k++) { int v = k & 1 ? b[k >> 1] & 15 : b[k >> 1] >> 4; if (v) dot(gx + i, gy + j, c, v + 1); }
    x += q.adv;
  }
  return x;
}
