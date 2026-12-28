// A small drawing surface: 320 x 480, 16-bit colour, smooth text and corners.
#pragma once
#include <stdint.h>
#include "fonts.h"
constexpr int W = 320, H = 480;
constexpr uint16_t rgb(uint32_t c) { return (c >> 8 & 0xF800) | (c >> 5 & 0x07E0) | (c >> 3 & 0x1F); }
struct Gfx {
  uint16_t* px; int cx0 = 0, cy0 = 0, cx1 = W, cy1 = H;
  explicit Gfx(uint16_t* p) : px(p) {}
  void clip(int x, int y, int w, int h) { cx0 = x; cy0 = y; cx1 = x + w; cy1 = y + h; if (cx0 < 0) cx0 = 0; if (cy0 < 0) cy0 = 0; if (cx1 > W) cx1 = W; if (cy1 > H) cy1 = H; }
  void unclip() { cx0 = cy0 = 0; cx1 = W; cy1 = H; }
  void dot(int x, int y, uint16_t c, int a16);          // a16: 0..16
  void rect(int x, int y, int w, int h, uint16_t c);
  void round(int x, int y, int w, int h, int r, uint16_t c);
  void disc(float x, float y, float r, uint16_t c);
  void line(float x0, float y0, float x1, float y1, float w, uint16_t c);
  int text(int x, int y, const char* s, const Font& f, uint16_t c, int maxw = 9999);   // y = top. Returns the end x
};
int widthOf(const char* s, const Font& f, int n = 9999);
int nextChar(const char*& s);                           // UTF-8, anything not in the font becomes '?'
