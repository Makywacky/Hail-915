// Hail 915, proof of concept. Arduino core for ESP32 3.x, no other libraries.
// Board: ESP32S3 Dev Module. USB CDC On Boot: Enabled. Flash Size: 16MB. Partition Scheme: 16M Flash (3MB APP/9.9MB FATFS). PSRAM: OPI PSRAM.
// NOT ENCRYPTED: anyone with a similar radio can read the messages and positions.
#include <Preferences.h>
#include <LittleFS.h>
#include <SD.h>
#include "src/board/pins.h"
#include "src/board/radio.h"
#include "src/board/screen.h"
#include "src/board/gps.h"
#include "src/core/ui.h"

SPIClass lcdSpi(FSPI); Screen screen(lcdSpi); Radio radio; Gps gps; uint32_t gpsAt = 0, clockAt = 0; bool sdOk = false;

struct Machine : msg::Hal, UiHal {
  uint32_t ms() override { return millis(); }
  uint32_t rnd() override { return esp_random(); }
  uint32_t epoch() override { return gps.epoch ? gps.epoch + (millis() - clockAt) / 1000 : 0; }
  void save(const void* p, size_t n) override {            // new file first, then swap, so a power cut never loses the old one
    File f = LittleFS.open("/new.bin", "w"); if (!f) return; bool ok = f.write((const uint8_t*)p, n) == n; f.close(); if (ok) LittleFS.rename("/new.bin", "/state.bin");
  }
  size_t load(void* p, size_t max) override { File f = LittleFS.open("/state.bin", "r"); if (!f) return 0; size_t n = f.read((uint8_t*)p, max); f.close(); return n; }
  bool readTile(int z, int x, int y, uint8_t* to) override { if (!sdOk) return false; char p[48]; snprintf(p, sizeof p, "/maps/%d/%d/%d.til", z, x, y); File f = SD.open(p); if (!f) return false; bool ok = f.read(to, TILE) == TILE; f.close(); return ok; }
  void buzz() override { digitalWrite(PIN_VIB, HIGH); vibOff = millis() + 140; }
  uint32_t vibOff = 0;
} machine;

msg::Node* node; Ui* ui; uint16_t* pixels; bool awake = true; uint32_t usedAt = 0;

int batteryPercent() {                                     // the board halves the voltage
  static float v = 0; float now = analogReadMilliVolts(PIN_BAT) * 2 / 1000.0f; v = v ? v * .9f + now * .1f : now; static const float P[][2] = {{3.3f, 0}, {3.6f, 10}, {3.7f, 25}, {3.8f, 50}, {3.95f, 75}, {4.15f, 100}};
  if (v <= P[0][0]) return 1; for (int i = 1; i < 6; i++) if (v < P[i][0]) return P[i - 1][1] + (P[i][1] - P[i - 1][1]) * (v - P[i - 1][0]) / (P[i][0] - P[i - 1][0]); return 100;
}
void wake(bool on) { awake = on; usedAt = millis(); screen.light(on ? 200 : 0); if (on && node) node->changed++; }

void setup() {
  Serial.begin(115200);
  pinMode(PIN_PER_EN, OUTPUT); digitalWrite(PIN_PER_EN, LOW); pinMode(PIN_VIB, OUTPUT); digitalWrite(PIN_VIB, LOW); pinMode(PIN_AMP_EN, OUTPUT); digitalWrite(PIN_AMP_EN, LOW); pinMode(PIN_BAY_ON, OUTPUT); digitalWrite(PIN_BAY_ON, LOW);
  pinMode(PIN_POWER, INPUT_PULLUP); pinMode(PIN_TALK, INPUT_PULLUP); pinMode(PIN_VBUS, INPUT); pinMode(PIN_SD_CS, OUTPUT); digitalWrite(PIN_SD_CS, HIGH);
  if (!(pixels = (uint16_t*)ps_malloc(W * H * 2))) { while (true) { Serial.println("No PSRAM: choose PSRAM: OPI PSRAM in the Tools menu (N16R8 module)."); delay(2000); } }
  lcdSpi.begin(PIN_LCD_SCK, PIN_LCD_MISO, PIN_LCD_MOSI, -1); screen.begin(); sdOk = SD.begin(PIN_SD_CS, lcdSpi, 20000000); LittleFS.begin(true, "/littlefs", 5, "ffat");
  Serial1.setRxBufferSize(1024); Serial1.begin(9600, SERIAL_8N1, PIN_GPS_TX, -1); bool r = radio.begin();
  uint64_t mac = ESP.getEfuseMac(); node = new (ps_malloc(sizeof(msg::Node))) msg::Node(machine); ui = new (ps_malloc(sizeof(Ui))) Ui(*node, machine, machine, pixels);
  node->begin((uint16_t)(mac >> 32 ^ mac >> 16 ^ mac)); ui->radioOk = r; ui->cardOk = sdOk; ui->goTo(43.6532, -79.3832, 12);
  char n[12]; msg::numberText(node->number, n); Serial.printf("Hail 915 %s, radio %s, map card %s\n", n, r ? "ok" : "NOT FOUND", sdOk ? "ok" : "missing");
}

// The time line arrives a little after the second it names. The least delayed of the last 16 is the best one.
// GPS_LAG is a guess at that smallest delay. It is the same in every Hail, so an error in it does not matter between them.
void gpsClock() {
  static constexpr int GPS_LAG = 350; static int64_t s[16]; static int n = 0; uint32_t at = millis(); s[n++ % 16] = (int64_t)gps.epoch * 1000 - at; if (n < 3) return;
  int64_t best = s[0]; for (int i = 1; i < min(n, 16); i++) best = max(best, s[i]);
  radio.with([&](hop::Link& l) { l.gpsTime(at, (uint64_t)(best + at + GPS_LAG)); });
}

void loop() {
  uint32_t now = millis(); static uint8_t buf[256];
  static Radio::Packet in; while (radio.get(in)) node->received(in.d, in.n, in.rssi);
  radio.with([&](hop::Link& l) { l.voice(node->voiceMode(), node->voiceShared()); static uint32_t looked = 0; if (looked != node->searches) { looked = node->searches; l.search(); } if (l.wantsPacket()) if (size_t n = node->nextPacket(buf)) l.offer(buf, n, node->fastPacket ? hop::FAST : hop::FAR); });
  while (Serial1.available()) if (gps.feed(Serial1.read())) {
    gpsAt = now; if (gps.ok) clockAt = now; if (gps.ok && gps.epoch) gpsClock(); msg::Fix f; f.ok = gps.ok; f.lat = gps.lat; f.lon = gps.lon; f.kmh = min(255.0f, gps.kmh); f.battery = ui->battery; static msg::Fix shown; node->setFix(f); ui->satellites = gps.sats;
    if (f.ok != shown.ok || msg::metres(f, shown) > 5) { shown = f; node->changed++; }
  }
  if (node->fix.ok && now - gpsAt > 10000) { node->fix.ok = false; node->changed++; }
  node->loop();
  static uint32_t logAt = 0; if (now - logAt > 30000) { logAt = now; radio.with([&](hop::Link& l) { int r = l.rank(); Serial.printf("radio: time from %s, %lu sent, %lu search calls\n", r == 0 ? "GPS" : r < 200 ? "earlier GPS" : r == 200 ? "own guess" : "another unit", (unsigned long)l.packets, (unsigned long)l.probes); }); }
  static uint32_t batAt = 0; if (now - batAt > 5000 || !batAt) { batAt = now | 1; ui->battery = batteryPercent(); ui->charging = digitalRead(PIN_VBUS); }
  if (machine.vibOff && (int32_t)(now - machine.vibOff) >= 0) { digitalWrite(PIN_VIB, LOW); machine.vibOff = 0; }
  static bool pw = true; static uint32_t pwAt = 0; bool p = digitalRead(PIN_POWER);
  if (p != pw && now - pwAt > 30) { pwAt = now; pw = p; if (!p) wake(!awake); }                                    // power button: screen on and off
  if (!pw && now - pwAt > 3000) { screen.light(0); node->changed++; delay(1800); node->loop(); while (!digitalRead(PIN_POWER)) delay(10); digitalWrite(PIN_PER_EN, HIGH); radio.end(); digitalWrite(PIN_RXEN, LOW); esp_sleep_enable_ext0_wakeup((gpio_num_t)PIN_POWER, 0); esp_deep_sleep_start(); }   // hold 3 s: off
  static uint32_t tAt = 0; if (now - tAt >= 16) { tAt = now; int x, y, k = screen.touch(x, y); static bool eat = false; if (k >= 0) { usedAt = now; if (k == 0 && !awake) { eat = true; wake(true); } else if (!eat) ui->touch(k, x, y); if (k == 2) eat = false; } }
  if (awake && now - usedAt > 60000) wake(false);
  if (awake && ui->draw()) screen.show(pixels);
}
