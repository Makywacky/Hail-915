// A 0.96 inch 128 x 64 OLED (SSD1306) for testing a bare ESP32-S3 without the 4 inch screen. Used only when no 4 inch screen answers.
// 7 pins (SPI): GND, VCC 3.3 V, D0 to GPIO45, D1 to GPIO48, RES to GPIO39, DC to GPIO47, CS to GPIO13.
// 4 pins (I2C): GND, VCC 3.3 V, SCL to GPIO42, SDA to GPIO44.
#pragma once
#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include "pins.h"
#include "../core/gfx.h"
struct Oled {
  SPIClass& spi; explicit Oled(SPIClass& s) : spi(s) {} uint8_t i2c = 0;
  void out(bool data, const uint8_t* p, size_t n) {
    if (i2c) { while (n) { size_t k = min(n, (size_t)64); Wire.beginTransmission(i2c); Wire.write(data ? 0x40 : 0x00); Wire.write(p, k); Wire.endTransmission(); p += k; n -= k; } return; }
    spi.beginTransaction(SPISettings(8000000, MSBFIRST, SPI_MODE0)); digitalWrite(PIN_LCD_DC, data); digitalWrite(PIN_LCD_CS, LOW); spi.writeBytes(p, n); digitalWrite(PIN_LCD_CS, HIGH); spi.endTransaction();
  }
  void begin() {
    for (uint8_t a : {0x3C, 0x3D}) { Wire.beginTransmission(a); if (!Wire.endTransmission()) { i2c = a; break; } }
    if (!i2c) { ledcDetach(PIN_LCD_BL); pinMode(PIN_LCD_BL, OUTPUT); digitalWrite(PIN_LCD_BL, LOW); delay(10); digitalWrite(PIN_LCD_BL, HIGH); delay(10); }
    static const uint8_t I[] = {0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40, 0x8D, 0x14, 0x20, 0x00, 0xA1, 0xC8, 0xDA, 0x12, 0x81, 0xCF, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6, 0x2E, 0xAF}; out(false, I, sizeof I);
  }
  void on(bool v) { uint8_t c = v ? 0xAF : 0xAE; out(false, &c, 1); }
  void show(const uint16_t* px) {                          // the top left corner of the drawing, bright = lit
    static uint8_t b[1024]; memset(b, 0, sizeof b); for (int y = 0; y < 64; y++) for (int x = 0; x < 128; x++) if ((px[y * W + x] >> 5 & 63) > 28) b[y / 8 * 128 + x] |= 1 << (y & 7);
    static const uint8_t A[] = {0x21, 0, 127, 0x22, 0, 7}; out(false, A, sizeof A); out(true, b, sizeof b);
  }
};
