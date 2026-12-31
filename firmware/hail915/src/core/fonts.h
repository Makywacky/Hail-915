// Letters. The bitmaps are in typefaces.h, made by tools/make_fonts.py
#pragma once
#include <stdint.h>
struct Glyph { uint32_t at; uint8_t w, h; int8_t x, y; uint8_t adv; };
struct Font { const uint8_t* bits; const Glyph* g; uint8_t line, base, px; };
struct Family { const char* name; Font r[4], b[6]; };      // regular 13, 16, 19 and 23 pixels, bold 13, 16, 19, 23, 28 and 34
extern const Family FAMILIES[4];
