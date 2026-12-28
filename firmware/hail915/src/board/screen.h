// MSP4031: ST7796S screen and FT6336U touch.
#pragma once
#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include "pins.h"
struct Screen {
  SPIClass& spi; explicit Screen(SPIClass& s) : spi(s) {} bool was = false; int lx = 0, ly = 0;
  void cmd(uint8_t c, const uint8_t* d = nullptr, size_t n = 0) { spi.beginTransaction(SPISettings(40000000, MSBFIRST, SPI_MODE0)); digitalWrite(PIN_LCD_CS, LOW); digitalWrite(PIN_LCD_DC, LOW); spi.transfer(c); digitalWrite(PIN_LCD_DC, HIGH); if (n) spi.writeBytes(d, n); digitalWrite(PIN_LCD_CS, HIGH); spi.endTransaction(); }
  void begin() {
    pinMode(PIN_LCD_CS, OUTPUT); digitalWrite(PIN_LCD_CS, HIGH); pinMode(PIN_LCD_DC, OUTPUT); delay(150);
    static const uint8_t I[] = {0xF0,1,0xC3, 0xF0,1,0x96, 0x36,1,0x48, 0x3A,1,0x55, 0xB4,1,0x01, 0xB7,1,0xC6, 0xE8,8,0x40,0x8A,0x00,0x00,0x29,0x19,0xA5,0x33, 0xC1,1,0x06, 0xC2,1,0xA7, 0xC5,1,0x18,
      0xE0,14,0xF0,0x09,0x0B,0x06,0x04,0x15,0x2F,0x54,0x42,0x3C,0x17,0x14,0x18,0x1B, 0xE1,14,0xE0,0x09,0x0B,0x06,0x04,0x03,0x2B,0x43,0x42,0x3B,0x16,0x14,0x17,0x1B, 0xF0,1,0x3C, 0xF0,1,0x69};
    cmd(0x01); delay(120); cmd(0x11); delay(120); for (size_t i = 0; i < sizeof I; i += 2 + I[i + 1]) cmd(I[i], I + i + 2, I[i + 1]); delay(20); cmd(0x29);
    ledcAttach(PIN_LCD_BL, 5000, 8); light(200); Wire.begin(PIN_SDA, PIN_SCL, 400000);
  }
  void light(int v) { ledcWrite(PIN_LCD_BL, v); }
  void show(const uint16_t* px) {
    static const uint8_t x[] = {0, 0, 1, 0x3F}, y[] = {0, 0, 1, 0xDF}; cmd(0x2A, x, 4); cmd(0x2B, y, 4);
    spi.beginTransaction(SPISettings(40000000, MSBFIRST, SPI_MODE0)); digitalWrite(PIN_LCD_CS, LOW); digitalWrite(PIN_LCD_DC, LOW); spi.transfer(0x2C); digitalWrite(PIN_LCD_DC, HIGH);
    for (int r = 0; r < 480; r += 8) spi.writePixels(px + r * 320, 320 * 8 * 2); digitalWrite(PIN_LCD_CS, HIGH); spi.endTransaction();
  }
  int touch(int& x, int& y) {                              // -1 nothing, 0 down, 1 move, 2 up
    Wire.beginTransmission(0x38); Wire.write(0x02); if (Wire.endTransmission(false) || Wire.requestFrom(0x38, 5) != 5) return -1; uint8_t b[5]; for (uint8_t& v : b) v = Wire.read();
    int n = b[0] & 15; if (n == 0 || n > 2) { if (!was) return -1; was = false; x = lx; y = ly; return 2; }
    lx = x = constrain((b[1] & 15) << 8 | b[2], 0, 319); ly = y = constrain((b[3] & 15) << 8 | b[4], 0, 479); int k = was ? 1 : 0; was = true; return k;
  }
};
