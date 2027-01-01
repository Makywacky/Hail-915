// The motion sensor of board v18 from draft 14 on, an LSM6DS3TR-C on the wires of the touch chip. It loses its power in standby and is set up again after it. Boards without it go on as before.
#pragma once
#include <Arduino.h>
#include <Wire.h>
struct Sensor {
  static constexpr uint8_t AT = 0x6A, WHO = 0x0F, ME = 0x6A; bool ok = false; float x = 0, y = 0, z = 0;
  bool set(uint8_t r, uint8_t v) { Wire.beginTransmission(AT); Wire.write(r); Wire.write(v); return !Wire.endTransmission(); }
  bool get(uint8_t r, uint8_t* p, uint8_t n) { Wire.beginTransmission(AT); Wire.write(r); if (Wire.endTransmission(false) || Wire.requestFrom(AT, n) != n) return false; while (n--) *p++ = Wire.read(); return true; }
  // It keeps its measurements for 6 s in a queue of its own, so none is missed while a picture goes to the screen. Both halves of a number together; saving power; 52 times a second, up to 2 g and 500 degrees a second
  bool begin() { uint8_t w = 0; return ok = get(WHO, &w, 1) && w == ME && set(0x12, 0x44) && set(0x15, 0x10) && set(0x16, 0x80) && set(0x11, 0x34) && set(0x10, 0x30) && set(0x0A, 0) && set(0x08, 0x09) && set(0x0A, 0x1E); }
  // each(ms ago, x, y, z in g, turning about x, y, z in degrees a second), the oldest first
  template <class F> bool read(F each) {
    uint8_t b[120]; if (!ok || !get(0x3A, b, 4)) return false; int words = b[0] | (b[1] & 7) << 8, off = (b[2] | (b[3] & 3) << 8) % 6; if (b[1] & 0x40) { ok = begin(); return false; }      // too late: the queue has run over, start it again
    if (off) { int k = 6 - off; if (words < k || !get(0x3E, b, 2 * k)) return false; words -= k; }
    int n = words / 6; if (!n) return false; for (int i = 0; i < n;) { int m = n - i > 10 ? 10 : n - i; if (!get(0x3E, b, 12 * m)) return false;
      for (int j = 0; j < m; j++, i++) { auto v = [&](int k) { const uint8_t* p = b + 12 * j + 2 * k; return (int16_t)(p[0] | p[1] << 8); }; x = v(3) * 61e-6f; y = v(4) * 61e-6f; z = v(5) * 61e-6f; each((n - 1 - i) * 1000 / 52, x, y, z, v(0) * .0175f, v(1) * .0175f, v(2) * .0175f); } }
    return true;
  }
};
