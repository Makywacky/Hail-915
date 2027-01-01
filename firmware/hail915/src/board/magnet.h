// The compass of board v18 from draft 16 on, a MEMSIC MMC5983MA on the wires of the touch chip. Boards without it do not answer and go on as before.
// It is magnetised one way, measured, magnetised the other way and measured again: half the difference is the field, without the chip's own error. In the axes of the motion sensor.
#pragma once
#include <Arduino.h>
#include <Wire.h>
struct Magnetometer {
  static constexpr uint8_t AT = 0x30; bool ok = false, calm = true; int stage = 0; uint32_t at = 0; int32_t one[3] = {0}; float x = 0, y = 0, z = 0;
  bool set(uint8_t r, uint8_t v) { Wire.beginTransmission(AT); Wire.write(r); Wire.write(v); return !Wire.endTransmission(); }
  bool get(uint8_t r, uint8_t* p, uint8_t n) { Wire.beginTransmission(AT); Wire.write(r); if (Wire.endTransmission(false) || Wire.requestFrom(AT, n) != n) return false; while (n--) *p++ = Wire.read(); return true; }
  bool begin() { uint8_t w = 0; stage = 0; at = millis(); return ok = get(0x2F, &w, 1) && w == 0x30 && set(0x0A, 0); }      // 100 measurements a second at most, the quietest way
  // Call it all the time. disturbed: the radio sends or the motor turns. True when there is a new measurement, about 12 times a second
  bool loop(uint32_t now, bool disturbed) {
    if (!ok) return false; calm &= !disturbed; if (stage == 0) { if (now - at < 60) return false; at = now; calm = !disturbed; if (set(0x09, 0x08)) stage = 1; return false; }
    if (stage == 1 || stage == 3) { if (now - at < 2) return false; at = now; if (set(0x09, 0x01)) stage++; else stage = 0; return false; }
    if (now - at < 9) return false; uint8_t b[7], s = 0; if (!get(0x08, &s, 1)) { stage = 0; return false; } if (!(s & 1)) { if (now - at > 60) stage = 0; return false; } if (!get(0x00, b, 7)) { stage = 0; return false; }
    int32_t v[3]; for (int i = 0; i < 3; i++) v[i] = (int32_t)b[2 * i] << 10 | (int32_t)b[2 * i + 1] << 2 | (b[6] >> (6 - 2 * i) & 3); at = now;
    if (stage == 2) { memcpy(one, v, sizeof one); stage = set(0x09, 0x10) ? 3 : 0; return false; }
    stage = 0; float X = (one[0] - v[0]) / 32768.f, Y = (one[1] - v[1]) / 32768.f, Z = (one[2] - v[2]) / 32768.f; x = Y; y = -X; z = -Z; return calm;      // 16384 counts in a gauss
  }
};
