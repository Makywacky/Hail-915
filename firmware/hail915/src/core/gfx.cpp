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
  if (x1 <= x) return; const uint32_t two = c | (uint32_t)c << 16;      // most of a picture is made here, so two dots at a time
  for (; y < y1; y++) { uint16_t *p = px + y * W + x, *e = px + y * W + x1; if ((uintptr_t)p & 2) *p++ = c; uint32_t *q = (uint32_t*)p, *f = q + (e - p) / 2; for (; f - q >= 8; q += 8) q[0] = q[1] = q[2] = q[3] = q[4] = q[5] = q[6] = q[7] = two; while (q < f) *q++ = two; if ((uint16_t*)q < e) *(uint16_t*)q = c; }
}
static int cover(float d) { return d <= 0 ? 0 : d >= 1 ? 16 : (int)(d * 16 + .5f); }
void Gfx::round(int x, int y, int w, int h, int r, uint16_t c) {
  if (r > w / 2) r = w / 2; if (r > h / 2) r = h / 2; if (y >= cy1 || y + h <= cy0 || x >= cx1 || x + w <= cx0) return;
  rect(x, y + r, w, h - 2 * r, c); rect(x + r, y, w - 2 * r, r, c); rect(x + r, y + h - r, w - 2 * r, r, c);
  for (int j = 0; j < r; j++) for (int i = 0; i < r; i++) { float a = r - i - .5f, b = r - j - .5f; int v = cover(r + .5f - sqrtf(a * a + b * b)); if (!v) continue;
    dot(x + i, y + j, c, v); dot(x + w - 1 - i, y + j, c, v); dot(x + i, y + h - 1 - j, c, v); dot(x + w - 1 - i, y + h - 1 - j, c, v); }
}
void Gfx::disc(float x, float y, float r, uint16_t c) {
  int a0 = (int)floorf(x - r - 1), a1 = (int)floorf(x + r + 1), b0 = (int)floorf(y - r - 1), b1 = (int)floorf(y + r + 1); if (a0 < cx0) a0 = cx0; if (a1 >= cx1) a1 = cx1 - 1; if (b0 < cy0) b0 = cy0; if (b1 >= cy1) b1 = cy1 - 1;      // only what can be seen: off the edge of a list it costs nothing
  for (int j = b0; j <= b1; j++) for (int i = a0; i <= a1; i++) { float a = i + .5f - x, b = j + .5f - y; dot(i, j, c, cover(r + .5f - sqrtf(a * a + b * b))); }
}
void Gfx::line(float x0, float y0, float x1, float y1, float w, uint16_t c) {
  float dx = x1 - x0, dy = y1 - y0, l = dx * dx + dy * dy; int ax = (int)fminf(x0, x1) - 3, bx = (int)fmaxf(x0, x1) + 3, ay = (int)fminf(y0, y1) - 3, by = (int)fmaxf(y0, y1) + 3;
  if (ax < cx0) ax = cx0; if (bx >= cx1) bx = cx1 - 1; if (ay < cy0) ay = cy0; if (by >= cy1) by = cy1 - 1;
  const float reach = fabsf(dy) > .01f ? (w / 2 + 1) * sqrtf(l) / fabsf(dy) + 1 : 1e9f;      // in each row only the dots close to the line
  for (int j = ay; j <= by; j++) { int i0 = ax, i1 = bx; if (reach < W) { float m = x0 + (j + .5f - y0) * dx / dy; if (m - reach > i0) i0 = (int)(m - reach); if (m + reach < i1) i1 = (int)(m + reach) + 1; if (i1 > bx) i1 = bx; }
    for (int i = i0; i <= i1; i++) { float px_ = i + .5f - x0, py = j + .5f - y0, t = l > 0 ? (px_ * dx + py * dy) / l : 0; t = t < 0 ? 0 : t > 1 ? 1 : t; float a = px_ - t * dx, b = py - t * dy; dot(i, j, c, cover(w / 2 + .5f - sqrtf(a * a + b * b))); } }
}
void Gfx::arrow(float x, float y, float r, float deg, uint16_t c, float wide) {
  float a = deg * .0174532925f, s = sinf(a), k = cosf(a); const float P[4][2] = {{0, -r}, {wide * r, .75f * r}, {0, .42f * r}, {-wide * r, .75f * r}}; float q[4][2]; for (int i = 0; i < 4; i++) { q[i][0] = x + P[i][0] * k - P[i][1] * s; q[i][1] = y + P[i][0] * s + P[i][1] * k; }
  int a0 = (int)(x - r * 1.1f) - 1, a1 = (int)(x + r * 1.1f) + 1, b0 = (int)(y - r * 1.1f) - 1, b1 = (int)(y + r * 1.1f) + 1; if (a0 < cx0) a0 = cx0; if (a1 >= cx1) a1 = cx1 - 1; if (b0 < cy0) b0 = cy0; if (b1 >= cy1) b1 = cy1 - 1;
  float n[2][3][3]; for (int h = 0; h < 2; h++) for (int e = 0; e < 3; e++) { static const int T[2][3] = {{0, 1, 2}, {0, 2, 3}}; const float *u = q[T[h][e]], *v = q[T[h][(e + 1) % 3]]; float dx = v[0] - u[0], dy = v[1] - u[1], l = sqrtf(dx * dx + dy * dy); n[h][e][0] = -dy / l; n[h][e][1] = dx / l; n[h][e][2] = -(n[h][e][0] * u[0] + n[h][e][1] * u[1]); }
  for (int j = b0; j <= b1; j++) for (int i = a0; i <= a1; i++) { int most = 0; for (int h = 0; h < 2; h++) { float d = 9; for (int e = 0; e < 3; e++) { float v = n[h][e][0] * (i + .5f) + n[h][e][1] * (j + .5f) + n[h][e][2] + ((h == 0 && e == 2) || (h == 1 && e == 0) ? 1 : 0); if (v < d) d = v; } int v = cover(d + .5f); if (v > most) most = v; } dot(i, j, c, most); }
}
int nextChar(const char*& s) {
  uint8_t c = *s; if (!c) return -1; s++; int u = c;
  if (c >= 0xF0) u = '?'; else if (c >= 0xE0) u = '?'; else if (c >= 0xC0) u = (c & 31) << 6 | (*s & 63); else if (c >= 0x80) u = '?';
  while (((uint8_t)*s & 0xC0) == 0x80) s++;
  if (u >= 32 && u < 127) return u - 32; if (u >= 160 && u < 256) return u - 160 + 95; return '?' - 32;
}
int widthOf(const char* s, const Font& f, int n) { int w = 0; const char* e = s; for (int g; (int)(e - s) < n && (g = nextChar(e)) >= 0;) w += f.g[g].adv; return w; }
int Gfx::text(int x, int y, const char* s, const Font& f, uint16_t c, int maxw) {
  const bool out = y - f.line >= cy1 || y + 2 * f.line <= cy0;      // above or below: only count
  const uint32_t C = (c | (uint32_t)c << 16) & 0x07E0F81F;
  int end = x + maxw; bool cut = maxw < 9999 && widthOf(s, f) > maxw; if (cut) end -= 3 * f.g['.' - 32].adv;
  for (int g;;) {
    g = nextChar(s); if (g < 0) break;
    if (cut && x + f.g[g].adv > end) { cut = false; end = 9999; s = "..."; continue; }
    if (out) { x += f.g[g].adv; continue; }
    const Glyph& q = f.g[g]; const uint8_t* b = f.bits + q.at; int gx = x + q.x, gy = y + f.base - q.y, k = 0;
    int i0 = gx < cx0 ? cx0 - gx : 0, i1 = gx + q.w > cx1 ? cx1 - gx : q.w, j0 = gy < cy0 ? cy0 - gy : 0, j1 = gy + q.h > cy1 ? cy1 - gy : q.h;
    for (int j = j0; j < j1; j++) { uint16_t* d = px + (gy + j) * W + gx; k = j * q.w + i0; for (int i = i0; i < i1; i++, k++) { int v = k & 1 ? b[k >> 1] & 15 : b[k >> 1] >> 4; if (!v) continue; if (v == 15) { d[i] = c; continue; }
      uint32_t D = (d[i] | (uint32_t)d[i] << 16) & 0x07E0F81F; D = (D + (((C - D) * ((v + 1) * 2)) >> 5)) & 0x07E0F81F; d[i] = D | D >> 16; } }
    x += q.adv;
  }
  return x;
}
