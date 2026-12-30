// The Hail's own small Wi-Fi network, only while the phone app sends a map. Name and password are new each time and go to the phone over Bluetooth.
#pragma once
#include <Arduino.h>
#include <SD.h>
#include <WiFi.h>
#include "../core/maps.h"
struct MapWifi : maps::Store {
  bool on = false, card = false; char name[24] = {0}, pass[17] = {0}, key[maps::KEY + 1] = {0}; uint32_t got = 0, lastAt = 0; bool changed = false; uint32_t free_ = 0;
  bool begin(const char* number) {
    if (on) return true; if (!packed && !(packed = (uint8_t*)ps_malloc(maps::MAX_PACKED))) return false; if (!tile && !(tile = (uint8_t*)ps_malloc(maps::TILE))) return false;
    snprintf(name, sizeof name, "Hail %s", number); random_(pass, 16); random_(key, maps::KEY); WiFi.persistent(false); WiFi.mode(WIFI_AP);
    if (!WiFi.softAP(name, pass, 6, 0, 1)) { WiFi.mode(WIFI_OFF); return false; } server.begin(); server.setNoDelay(true); in.memory(packed, tile); free_ = card ? (SD.totalBytes() - SD.usedBytes()) >> 20 : 0; got = 0; lastAt = millis(); madeZ = -1; return on = true;
  }
  void end() { if (!on) return; client.stop(); server.end(); WiFi.softAPdisconnect(true); WiFi.mode(WIFI_OFF); on = false; }
  // Called from the main loop. Takes what is there for at most about 40 ms, so the radio and the screen keep working.
  void loop() {
    if (!on) return; uint32_t now = millis();
    if (!client.connected()) { if (busy) { busy = false; } NetworkClient c = server.accept(); if (c) { client = c; client.setNoDelay(true); in.open(key); busy = true; lastAt = now; } }
    if (busy) while (millis() - now < 40) {
      int have = client.available(); size_t k = in.room(); if (k > 1460) k = 1460; if (have > 0 && k) { static uint8_t b[1460]; int n = client.read(b, min((size_t)have, k)); if (n <= 0) break; in.feed(b, n); lastAt = millis(); }
      uint8_t r[64]; size_t z = in.take(r); if (z) client.write(r, z); if (in.tiles) { got += in.tiles; in.tiles = 0; }
      if (in.broken || in.ended) { delay(20); client.stop(); busy = false; if (in.ended) lastAt = millis() - 75000; break; } if (have <= 0) break;      // finished: a little time for more, then off
    }
    if (millis() - lastAt > 90000) end();
  }
  bool save(int z, uint32_t x, uint32_t y, const uint8_t* t) override {
    char p[48]; if (madeZ != z || madeX != x) { SD.mkdir("/maps"); snprintf(p, sizeof p, "/maps/%d", z); SD.mkdir(p); snprintf(p, sizeof p, "/maps/%d/%lu", z, (unsigned long)x); SD.mkdir(p); madeZ = z; madeX = x; }
    File f = SD.open("/maps/new", FILE_WRITE); if (!f) return false; bool ok = f.write(t, maps::TILE) == maps::TILE; f.close(); if (!ok) { SD.remove("/maps/new"); return false; }      // under another name first, so a power cut leaves no half tile
    path(p, z, x, y); SD.remove(p); changed = true; return SD.rename("/maps/new", p);
  }
  void remove(int z, uint32_t x, uint32_t y) override { char p[48]; path(p, z, x, y); SD.remove(p); changed = true; }
  uint32_t freeMB() override { return free_; }                    // counted once, that can take a second or two
 private:
  NetworkServer server{maps::PORT}; NetworkClient client; uint8_t* packed = nullptr; uint8_t* tile = nullptr; bool busy = false; int madeZ = -1; uint32_t madeX = 0;
  maps::Receiver in{*this};
  static void path(char* p, int z, uint32_t x, uint32_t y) { snprintf(p, 48, "/maps/%d/%lu/%lu.til", z, (unsigned long)x, (unsigned long)y); }
  static void random_(char* o, int n) { static const char A[] = "abcdefghjkmnpqrstuvwxyz23456789"; for (int i = 0; i < n; i++) o[i] = A[esp_random() % 31]; o[n] = 0; }
};
