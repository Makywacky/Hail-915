// The GPS chip of board v18 from draft 15 on, a u-blox MAX-M10S. It starts with one position a second at 9600 baud and is set over the wires of the touch chip: ten a second at 115200,
// with GPS, Galileo and GLONASS (with all four systems it manages only five). Its positions come in on the serial line as from the older module, which does not answer here and stays as it is.
#pragma once
#include <Arduino.h>
#include <Wire.h>
struct Ublox {
  static constexpr uint8_t AT = 0x42; bool found = false, chosen = false, walks = false; uint32_t at = 0, heardAt = 0, heard = 0; int tries = 0, again = 0; uint8_t b[128]; size_t n = 0;
  void set(uint32_t key, uint32_t v) { static const uint8_t SIZE[] = {0, 1, 1, 2, 4, 8}; for (int i = 0; i < 4; i++) b[n++] = key >> 8 * i; for (int i = 0; i < SIZE[key >> 28 & 7]; i++) b[n++] = v >> 8 * i; }
  void start() { static const uint8_t H[] = {0xB5, 0x62, 0x06, 0x8A, 0, 0, 0, 3, 0, 0}; memcpy(b, H, n = sizeof H); }      // CFG-VALSET, for now and for the memory that the battery keeps
  bool send() { size_t l = n - 6; b[4] = l; b[5] = l >> 8; uint8_t x = 0, y = 0; for (size_t i = 2; i < n; i++) y += x += b[i]; b[n++] = x; b[n++] = y; Wire.beginTransmission(AT); Wire.write(b, n); return !Wire.endTransmission(); }
  bool setup() {
    start(); set(0x30210001, 100); set(0x209100ac, 1); set(0x209100bb, 1); set(0x209100d4, 1); set(0x209100ca, 0); set(0x209100c0, 0); set(0x209100c5, 0); set(0x209100b1, 0);      // ms between positions; the lines RMC, GGA and GST (how sure it is), without GLL, GSA, GSV and VTG
    set(0x10720002, 0); set(0x40520001, 115200); if (!send()) return false;                                                                                         // no lines on these wires; baud
    if (!chosen) { start(); set(0x1031001f, 1); set(0x10310021, 1); set(0x10310025, 1); set(0x10310022, 0); set(0x10310020, 1); set(0x10360004, 1); set(0x10230001, 1); chosen = send(); }                                    // corrections from the satellites for that (WAAS, EGNOS); and it works out by itself where the satellites will be for the next days, for a quicker start. This starts its search again, so only once
    return true;
  }
  // It can reckon with someone on foot, which makes the place calmer, but only up to 108 km/h
  void speed(uint32_t now, float kmh) { static uint32_t fastAt = 0; if (kmh > 25) fastAt = now | 1; bool w = !fastAt || now - fastAt > 60000; if (!found || w == walks) return; start(); b[7] = 1; set(0x20110021, w ? 3 : 0); if (send()) walks = w; }
  void power() { found = walks = false; tries = again = 0; at = millis(); }      // it has just been switched on
  // lines: how many good lines have come in so far
  void loop(uint32_t now, uint32_t lines) {
    if (lines != heard) { heard = lines; heardAt = now; again = 0; }
    if (!found) { if (tries >= 20 || now - at < 250) return; at = now; tries++; Wire.beginTransmission(AT); if (Wire.endTransmission() || !setup()) return; found = true; heardAt = now; Serial1.updateBaudRate(115200); return; }
    if (now - heardAt > 3000 && now - at > 3000) { at = now; setup(); Serial1.updateBaudRate(++again % 3 ? 115200 : 9600); }      // nothing to read: once more, and now and then a look at the speed it starts with
  }
};
