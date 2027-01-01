// The motion sensor of board v18 from draft 14 on, an LSM6DS3TR-C on the wires of the touch chip. It loses its power in standby and is set up again after it. Boards without it go on as before.
#pragma once
#include <Arduino.h>
#include <Wire.h>
struct Sensor {
  static constexpr uint8_t AT = 0x6A, WHO = 0x0F, ME = 0x6A, ACC = 0x28; bool ok = false; float x = 0, y = 0, z = 0;
  bool set(uint8_t r, uint8_t v) { Wire.beginTransmission(AT); Wire.write(r); Wire.write(v); return !Wire.endTransmission(); }
  bool get(uint8_t r, uint8_t* p, uint8_t n) { Wire.beginTransmission(AT); Wire.write(r); if (Wire.endTransmission(false) || Wire.requestFrom(AT, n) != n) return false; while (n--) *p++ = Wire.read(); return true; }
  bool begin() { uint8_t w = 0; return ok = get(WHO, &w, 1) && w == ME && set(0x12, 0x44) && set(0x15, 0x10) && set(0x11, 0) && set(0x10, 0x30); }      // both halves of a number together; saving power; no gyroscope; 52 times a second, up to 2 g
  bool read() { uint8_t b[6]; if (!ok || !get(ACC, b, 6)) return false; auto g = [&](int i) { return (int16_t)(b[i] | b[i + 1] << 8) * 61e-6f; }; x = g(0); y = g(2); z = g(4); return true; }
};
