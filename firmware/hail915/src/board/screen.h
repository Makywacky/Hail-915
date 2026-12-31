// The 4 inch screen, 320 x 480. Boards up to v17: MSP4031, ST7796S with FT6336U touch. Board v18: bare panel, ILI9488 or ST7796, with NS2009 resistive touch.
#pragma once
#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include "pins.h"
#include "../core/press.h"
#include "../core/lines.h"
struct Screen {
  SPIClass& spi; explicit Screen(SPIClass& s) : spi(s) {} bool was = false; int lx = 0, ly = 0;
#ifdef LCD_ILI9488
  static constexpr uint32_t HZ = 26700000; static constexpr int BYTES = 3;      // over SPI this chip only takes 18-bit colour
#else
  static constexpr uint32_t HZ = 40000000; static constexpr int BYTES = 2;
#endif
#if BOARD >= 18
  static constexpr uint8_t TOUCH = 0x48; Press press; Calib calib;
#else
  static constexpr uint8_t TOUCH = 0x38;
#endif
  uint32_t hz = HZ;                                        // both chips run outside their data sheet (15 and 20 MHz) like most boards do. A key in the serial monitor tries other speeds
  // How often the panel draws itself from its own memory. As fast as the chip can while something moves, slower when the picture stands still: that saves a little power.
  // ST7796S: 10 MHz / ((168 + 16 + 32 * (15 - n)) * 484), so 15 gives 112 a second, 10 gives 60 and 8 gives 51. The ILI9488 has the same steps, with 117 at the top as far as known.
  int rateNow = -1; void rate(bool quick) {
    int n = quick ? 15 : 8; if (n == rateNow) return; rateNow = n; uint8_t v[] = {(uint8_t)(n << 4), 0x10};
#ifdef LCD_ILI9488
    v[1] = 0x11; cmd(0xB1, v, 2);
#else
    static const uint8_t A = 0xC3, B = 0x96, C = 0x3C, D = 0x69; cmd(0xF0, &A, 1); cmd(0xF0, &B, 1); cmd(0xB1, v, 2); cmd(0xF0, &C, 1); cmd(0xF0, &D, 1);
#endif
  }
  void cmd(uint8_t c, const uint8_t* d = nullptr, size_t n = 0) { spi.beginTransaction(SPISettings(hz, MSBFIRST, SPI_MODE0)); digitalWrite(PIN_LCD_CS, LOW); digitalWrite(PIN_LCD_DC, LOW); spi.transfer(c); digitalWrite(PIN_LCD_DC, HIGH); if (n) spi.writeBytes(d, n); digitalWrite(PIN_LCD_CS, HIGH); spi.endTransaction(); }
  void begin() {
    pinMode(PIN_LCD_CS, OUTPUT); digitalWrite(PIN_LCD_CS, HIGH); pinMode(PIN_LCD_DC, OUTPUT); delay(150);
#ifdef LCD_ILI9488                                         // values as in TFT_eSPI
    static const uint8_t I[] = {0xE0,15,0x00,0x03,0x09,0x08,0x16,0x0A,0x3F,0x78,0x4C,0x09,0x0A,0x08,0x16,0x1A,0x0F, 0xE1,15,0x00,0x16,0x19,0x03,0x0F,0x05,0x32,0x45,0x46,0x04,0x0E,0x0D,0x35,0x37,0x0F, 0xC0,2,0x17,0x15, 0xC1,1,0x41,
      0xC5,3,0x00,0x12,0x80, 0x36,1,0x48, 0x3A,1,0x66, 0xB0,1,0x00, 0xB1,2,0xA0,0x11, 0xB4,1,0x02, 0xB6,3,0x02,0x02,0x3B, 0xB7,1,0xC6, 0xF7,4,0xA9,0x51,0x2C,0x82};
#else
    static const uint8_t I[] = {0xF0,1,0xC3, 0xF0,1,0x96, 0x36,1,0x48, 0x3A,1,0x55, 0xB4,1,0x01, 0xB7,1,0xC6, 0xE8,8,0x40,0x8A,0x00,0x00,0x29,0x19,0xA5,0x33, 0xC1,1,0x06, 0xC2,1,0xA7, 0xC5,1,0x18,
      0xE0,14,0xF0,0x09,0x0B,0x06,0x04,0x15,0x2F,0x54,0x42,0x3C,0x17,0x14,0x18,0x1B, 0xE1,14,0xE0,0x09,0x0B,0x06,0x04,0x03,0x2B,0x43,0x42,0x3B,0x16,0x14,0x17,0x1B, 0xF0,1,0x3C, 0xF0,1,0x69};
#endif
    cmd(0x01); delay(120); cmd(0x11); delay(120); for (size_t i = 0; i < sizeof I; i += 2 + I[i + 1]) cmd(I[i], I + i + 2, I[i + 1]);
#ifdef LCD_INVERT
    cmd(0x21);                                             // some panels show every colour as its opposite: build with -DLCD_INVERT
#endif
    delay(20); cmd(0x29);
    ledcAttach(PIN_LCD_BL, 5000, 8); light(200); Wire.begin(PIN_SDA, PIN_SCL, 400000); mirror.all = true; mirror.a = mirror.v = 0; mirror.b = H; was = false; rateNow = -1; if (!mirror.mem) mirror.mem = (uint16_t*)ps_malloc(W * H * 2);
#if BOARD >= 18
    press.reset();
#endif
  }
  void light(int v) { ledcWrite(PIN_LCD_BL, v); }
  uint32_t sentBytes = 0;
  Mirror mirror; bool rolls = true;                        // rolls: lists move inside the panel's memory. A key in the serial monitor turns it off, if a panel does it differently
  void show(const uint16_t* px, int from = 0, int to = H, Roll r = Roll()) { if (!rolls) { if (mirror.v) r.fresh = true; r.by = 0; } mirror.show(*this, px, from, to, r); }      // only what changed, and only between these lines
  void part(int a, int b) { int n = b - a, c = H - b; uint8_t v[] = {(uint8_t)(a >> 8), (uint8_t)a, (uint8_t)(n >> 8), (uint8_t)n, (uint8_t)(c >> 8), (uint8_t)c}; cmd(0x33, v, 6); }
  void begin(int line) { uint8_t v[] = {(uint8_t)(line >> 8), (uint8_t)line}; cmd(0x37, v, 2); }
  void send(int x0, int x1, int row, const uint16_t* px, int lines) {
    uint8_t x[] = {(uint8_t)(x0 >> 8), (uint8_t)x0, (uint8_t)((x1 - 1) >> 8), (uint8_t)(x1 - 1)}, y[] = {(uint8_t)(row >> 8), (uint8_t)row, (uint8_t)((row + lines - 1) >> 8), (uint8_t)(row + lines - 1)}; cmd(0x2A, x, 4); cmd(0x2B, y, 4);
    spi.beginTransaction(SPISettings(hz, MSBFIRST, SPI_MODE0)); digitalWrite(PIN_LCD_CS, LOW); digitalWrite(PIN_LCD_DC, LOW); spi.transfer(0x2C); digitalWrite(PIN_LCD_DC, HIGH);
    int w = x1 - x0; static uint8_t b[W * 8 * 3]; size_t k = 0; sentBytes += w * lines * BYTES;      // collected in quick memory, and sent in large pieces
    for (int r = 0; r < lines; r++) {
      const uint16_t* p = px + r * W; if (k + w * BYTES > sizeof b) { spi.writeBytes(b, k); k = 0; }
      for (int i = 0; i < w; i++) { uint16_t c = p[i];
#ifdef LCD_ILI9488
        b[k++] = c >> 8 & 0xF8; b[k++] = c >> 3 & 0xFC; b[k++] = c << 3;
#else
        b[k++] = c >> 8; b[k++] = c;
#endif
      }
    }
    if (k) spi.writeBytes(b, k); digitalWrite(PIN_LCD_CS, HIGH); spi.endTransaction();
  }
  // -1 nothing, 0 down, 1 move, 2 up
#if BOARD >= 18
  int read(uint8_t what) { Wire.beginTransmission(TOUCH); Wire.write(what); if (Wire.endTransmission(false) || Wire.requestFrom(TOUCH, (uint8_t)2) != 2) return 0; int h = Wire.read(), l = Wire.read(); return l & 15 ? 0 : h << 4 | l >> 4; }
  int touch(int& x, int& y) {                              // pressure first, and once more at the end: only then the two in between are sure
    int z = read(0xE0), a = 0, b = 0; if (z >= Press::HOLD) { a = read(0xC0); b = read(0xD0); z = min(z, read(0xE0)); } int k = press.feed(z, a, b);
    if (k >= 0) { x = constrain((int)calib.x(press.x, press.y), 0, W - 1); y = constrain((int)calib.y(press.x, press.y), 0, H - 1); } return k;
  }
#else
  int touch(int& x, int& y) {
    Wire.beginTransmission(TOUCH); Wire.write(0x02); if (Wire.endTransmission(false) || Wire.requestFrom(0x38, 5) != 5) return -1; uint8_t b[5]; for (uint8_t& v : b) v = Wire.read();
    int n = b[0] & 15; if (n == 0 || n > 2) { if (!was) return -1; was = false; x = lx; y = ly; return 2; }
    lx = x = constrain((b[1] & 15) << 8 | b[2], 0, 319); ly = y = constrain((b[3] & 15) << 8 | b[4], 0, 479); int k = was ? 1 : 0; was = true; return k;
  }
#endif
};
