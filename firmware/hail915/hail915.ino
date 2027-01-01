// Hail 915, proof of concept. Arduino core for ESP32 3.x, no other libraries.
// Board: ESP32S3 Dev Module. USB CDC On Boot: Enabled. Flash Size: 16MB. Partition Scheme: 16M Flash (3MB APP/9.9MB FATFS). PSRAM: OPI PSRAM.
// Encrypted between friends, see src/core/seal.cpp. No expert has checked it yet.
#include <bootloader_random.h>
#include <Preferences.h>
#include <LittleFS.h>
#include <fcntl.h>
#include <unistd.h>
#include <SD.h>
#include "src/board/pins.h"
#include "src/board/radio.h"
#include "src/board/screen.h"
#include "src/board/sensor.h"
#include "src/board/ublox.h"
#include "src/board/magnet.h"
#include "src/core/compass.h"
#include "src/core/motion.h"
#include "src/core/steady.h"
#include "src/board/gps.h"
#include "src/core/ui.h"
#include "src/core/phone.h"
#include "src/core/small.h"
#include "src/core/squeeze.h"
#include "src/board/bt.h"
#include "src/board/oled.h"
#include "src/board/sound.h"
#include "src/board/wifi.h"
#include "src/board/keeper.h"

SET_LOOP_TASK_STACK_SIZE(12 * 1024);      // the usual 8 kB is enough by calculation, but not by much with keys, files and the mesh on top of each other
SPIClass lcdSpi(FSPI); Screen screen(lcdSpi); Radio radio; Gps gps; Bt bt; Oled oled(lcdSpi); Sound sound; MapWifi wifi; Keeper keeper; bool bigScreen = true; msg::Phone* phone = nullptr; uint32_t gpsAt = 0, clockAt = 0; bool sdOk = false;

struct Machine : msg::Hal, UiHal {
  uint32_t ms() override { return millis(); }
  uint32_t rnd() override { return esp_random(); }
  uint32_t epoch() override { return gps.epoch ? gps.epoch + (millis() - clockAt) / 1000 : phone ? phone->epoch() : 0; }
  uint32_t radioTime() override { return netSeconds + (millis() - netAt) / 1000; } uint32_t netSeconds = 0, netAt = 0;      // the clock all Hails in range share
  void save(const void* p, size_t n) override { keeper.put(Keeper::STATE, p, n); }
  size_t load(void* p, size_t max) override { File f = LittleFS.open("/state.bin", "r"); if (!f) return 0; size_t n = f.read((uint8_t*)p, max); f.close(); return n; }
  bool readTile(int z, int x, int y, uint8_t* to) override { if (!sdOk) return false; char p[48]; snprintf(p, sizeof p, "/sd/maps/%d/%d/%d.til", z, x, y); int f = open(p, O_RDONLY);      // not with SD.open(): that asks the card for 4 kB at a time, this for as much as lies in one piece
#if BOARD >= 18
    if (f < 0) { static uint32_t at = 0; if (millis() - at > 1000) { File d = SD.open("/"); if (d) d.close(); else sdOk = false; at = millis(); } return false; }      // no such tile, or no card any more? Each question to a missing card takes half a second
#endif
    if (f < 0) return false; int got = 0, n; while (got < TILE && (n = read(f, to + got, TILE - got)) > 0) got += n; close(f); return got == TILE; }
  void buzz() override; void click() override { digitalWrite(PIN_VIB, HIGH); if (!vibOff) vibOff = mark(millis() + 18); }
  void beep(int hz, int ms, bool sound, bool buzz) override;
  void keepLook(const void* p, size_t n) override { keeper.put(Keeper::LOOK, p, n); }
  void keepTrack(const void* p, size_t n) override { keeper.put(Keeper::TRACK, p, n); }
  size_t trackKept(void* p, size_t n) override { File f = LittleFS.open("/track.bin", "r"); if (!f) return 0; size_t k = f.read((uint8_t*)p, n); f.close(); return k; }
  size_t lookKept(void* p, size_t n) override { File f = LittleFS.open("/look.bin", "r"); if (!f) return 0; size_t k = f.read((uint8_t*)p, n); f.close(); return k; }
  uint32_t vibOff = 0;
  void hear(uint32_t from) override; void sound(msg::Quality q, uint16_t at, const uint8_t* d) override { ::sound.add(q, at, d); } void hearEnd() override { ::sound.liveEnd(); }
  void tried(bool far, bool ok, int rssi) override;      // the range test, for the table on the memory card
  void clip(uint32_t from, const uint8_t* p, size_t n) override; void play(uint32_t number, uint16_t seq) override;
} machine;

msg::Node* node; Ui* ui; uint16_t* pixels; bool awake = true; uint32_t usedAt = 0;
void Machine::beep(int hz, int ms, bool s, bool b) { if (::sound.playing() || ::sound.recording() || node->talkFrom) return; if (s) ::sound.beep(hz, ms, node->volume); if (b) { digitalWrite(PIN_VIB, HIGH); vibOff = mark(millis() + max(ms, 50)); } }
void Machine::buzz() { if (ui && ui->look.quiet) return; digitalWrite(PIN_VIB, HIGH); vibOff = mark(millis() + 140); }

void Machine::tried(bool far, bool ok, int rssi) {
  msg::Contact* c = node->find(node->trial.who); const msg::Fix &f = node->fix; char b[160]; double m = c && c->pos.ok && f.ok ? msg::metres(f, c->pos) : -1;
  snprintf(b, sizeof b, "%lu,%s,%s,%d,%.6f,%.6f,%.0f,%d", (unsigned long)epoch(), far ? "far" : "long", ok ? "yes" : "no", ok ? rssi : 0, f.ok ? f.lat / 1e7 : 0., f.ok ? f.lon / 1e7 : 0., m, radio.hz); Serial.printf("range: %s\n", b);
  if (sdOk) { bool fresh = !SD.exists("/range.csv"); File o = SD.open("/range.csv", FILE_APPEND); if (o) { if (fresh) o.println("time,mode,answered,dBm,latitude,longitude,metres,Hz off"); o.println(b); o.close(); } }
}
static float volts = 0;
#if BOARD >= 18                                            // BL-5C, cut off at 3.0 V: resting voltages of an ordinary lithium-ion cell
static const float FULLNESS[][2] = {{3.2f, 0}, {3.45f, 5}, {3.68f, 10}, {3.74f, 20}, {3.77f, 30}, {3.79f, 40}, {3.82f, 50}, {3.87f, 60}, {3.93f, 70}, {4.0f, 80}, {4.08f, 90}, {4.17f, 100}}; constexpr int NOTALK_MV = 3150;
#else                                                      // cut off at 3.45 V
static const float FULLNESS[][2] = {{3.45f, 0}, {3.6f, 10}, {3.7f, 25}, {3.8f, 50}, {3.95f, 75}, {4.15f, 100}}; constexpr int NOTALK_MV = 3500;
#endif
int batteryPercent() {                                     // the board halves the voltage
  float& v = volts; float now = batteryMv() / 1000.0f; v = v ? v * .9f + now * .1f : now; auto& P = FULLNESS; constexpr int N = sizeof FULLNESS / sizeof *FULLNESS;
  if (v <= P[0][0]) return 1; for (int i = 1; i < N; i++) if (v < P[i][0]) return P[i - 1][1] + (P[i][1] - P[i - 1][1]) * (v - P[i - 1][0]) / (P[i][0] - P[i - 1][0]); return 100;
}
bool partsOn = true, glance = false; void parts(bool on); void wake(bool on); int talkPin();
void wake(bool on) { if (on && !partsOn) parts(true); awake = on; glance = false; usedAt = millis(); if (on && node) node->used(); if (!on && ui) ui->settle(); screen.light(on ? ui ? ui->look.pwm() : 200 : 0); if (on && node) node->changed++; }

int powerPin() { return node->rightHand ? PIN_TALK : PIN_POWER; }   // right hand mode swaps the two buttons
int talkPin() { return node->rightHand ? PIN_POWER : PIN_TALK; }

// Talking. The Talk button records while it is held. Frames go to the radio part as they come, or are kept for a voice message.
static void clipName(char* s, size_t n, uint32_t number, uint16_t seq) { snprintf(s, n, "/v%07lu-%05u", (unsigned long)number, seq); }
void Machine::hear(uint32_t from) { ::sound.live(); wake(true); ui->lastTalk = from; }
void Machine::clip(uint32_t from, const uint8_t* p, size_t n) {
  // keep it, and forget the ones whose message is gone
  std::vector<String> old; File d = LittleFS.open("/"); if (d) while (File f = d.openNextFile()) { String s = f.name(); if (s.startsWith("/")) s = s.substring(1); unsigned long num; unsigned seq; if (sscanf(s.c_str(), "v%7lu-%5u", &num, &seq) != 2) continue; bool still = false; for (int i = 0; i < node->nMessages; i++) still |= node->messages[i].number == num && node->messages[i].seq == seq; if (!still) old.push_back("/" + s); }
  for (String& s : old) LittleFS.remove(s);
  char s[32]; clipName(s, sizeof s, from, node->lastClip); File f = LittleFS.open(s, "w"); if (f) { f.write(p, n); f.close(); }
  wake(true); if (!node->clipMode && !::sound.recording() && !::sound.playing()) ::sound.play(p, n);        // set as walkie-talkie: let it be heard at once
}
void Machine::play(uint32_t number, uint16_t seq) {
  if (::sound.recording() || node->talkFrom) return; char s[32]; clipName(s, sizeof s, number, seq); File f = LittleFS.open(s, "r"); if (!f) return; std::vector<uint8_t> b(min((size_t)f.size(), (size_t)msg::MAX_CLIP)); size_t n = f.read(b.data(), b.size()); f.close(); if (n) ::sound.play(b.data(), n);
}
char news[40] = {0}; uint32_t newsAt = 0;
void tellUser(const char* s) { strlcpy(news, s, sizeof news); newsAt = millis(); machine.buzz(); }
#if BOARD >= 18
Sensor sensor; Lift lift; Steady steady; Ublox ublox; Magnetometer magnet; Compass compass;      // glance: lit because it was picked up, nobody has touched it yet
#endif
// The light on the back of board v18. It stays on when the screen goes dark, until half an hour after the last touch, unless the battery is nearly empty.
void motionOn() {
#if BOARD >= 18
  ublox.power(); magnet.begin(); if (sensor.begin()) { lift = Lift(); steady.slept(); compass.slept(); }
#endif
}
void pickedUp(uint32_t now) {
#if BOARD >= 18
  if (partsOn && sensor.ok && magnet.loop(now, radio.sending || machine.vibOff)) { float r[3] = {magnet.x, magnet.y, magnet.z}; compass.field(now, r, true, steady); steady.compass(now, compass.goodAt == now ? compass.facing(now, steady) : -1); }
  if (ui->wantTurn) { ui->wantTurn = false; if (compass.turning) compass.stop(); else if (magnet.ok && sensor.ok) compass.begin(); node->changed++; } if (compass.turning && awake) usedAt = now;
  if (compass.fresh) { compass.fresh = false; keeper.put(Keeper::MAGNET, &compass.own, sizeof compass.own); node->changed++; }
  { int t = compass.turning ? compass.done : -1; uint8_t c = !magnet.ok || !sensor.ok ? 0 : !compass.own.ok() ? 1 : compass.odd ? 3 : 2; if (t != ui->turning || c != ui->compass) { ui->turning = t; ui->compass = c; node->changed++; } } ui->facing = sensor.ok && partsOn ? compass.looks(now, steady, gps.ok ? gps.course : -1, gps.kmh) : -1;
  static uint32_t at = 0; if (!partsOn || !sensor.ok || now - at < 80) return; at = now; if (!sensor.read([&](uint32_t ago, float x, float y, float z, float gx, float gy, float gz) { steady.motion(now - ago, x, y, z, gx, gy, gz); compass.motion(now - ago, gx, gy, gz, steady); })) return;
  // not wake(): a Hail that swings in a bag must still go to standby
  if (lift.feed(now, sensor.x, sensor.y, sensor.z) && !awake && !ui->look.noLift) { awake = glance = true; ui->unseen = true; usedAt = now + 12000 - STAYS[ui->look.stay] * 1000; node->changed++; }
#endif
}
void torchLight(uint32_t now) {
#if BOARD >= 18
  static bool on = false; if (ui->torch && ((int32_t)(now - usedAt) > 1800000 || (ui->battery && ui->battery <= 5 && !ui->charging))) { ui->torchOff(); if (ui->battery <= 5) tellUser("Battery too low for the torch"); }
  if (ui->torch == on) return; on = ui->torch; radio.setTorch(on);
#endif
}
void talk(uint32_t now) {
  static bool was = false; static uint32_t at = 0, startAt = 0, to = 0; static bool mine = false, asClip = false; static uint8_t* kept = (uint8_t*)ps_malloc(msg::MAX_CLIP); static size_t n = 0; static uint8_t endWas = 0; static msg::Clip clipWas = msg::NO_CLIP;
  bool down = !digitalRead(talkPin()) && node->ready(); if (down && !awake) wake(true); Sound::Frame f;
  if (down != was && now - at > 30) {
    at = now; was = down;
    if (down && ui->torchOff()) usedAt = now;
    else if (down) {
      to = ui->talkTo(); if (!to) for (int i = 0; i < node->nContacts; i++) if (node->contacts[i].state == msg::FRIENDS) { to = to ? 1 : node->contacts[i].number; }      // only one friend: that one
      msg::Contact* c = to > 1 ? node->find(to) : nullptr; usedAt = now; node->used();
      if (!sound.ready) tellUser("The sound does not work"); else if (!c) tellUser("Open a chat first"); else if (c->state != msg::FRIENDS) tellUser("Not friends yet"); else if (node->talkFrom) tellUser("Wait until they finish"); else if (node->busyTalking()) tellUser("Still sending the last one");
      else { asClip = node->clipMode; mine = asClip || node->talkStart(to); if (mine) { ui->lastTalk = to; n = 0; startAt = now; news[0] = 0; endWas = 0; sound.quality = speech::FARQ; sound.record(); } }
    } else if (mine) sound.stop();
  }
  if (mine) {
    usedAt = now; while (sound.get(f)) { if (!asClip) node->talkFrame(speech::Quality(f.q), f.d, f.quiet); else if (kept && n + 13 <= (size_t)msg::MAX_CLIP) { memcpy(kept + n, f.d, 13); n += 13; } }
    sound.quality = asClip ? speech::FARQ : node->quality();
    if (down && now - startAt > (asClip ? 38000u : 300000u)) { sound.stop(); machine.buzz(); }
    // sending pulls a nearly empty battery down, and at some point the board cuts the power: better stop just before that
    static uint32_t lookAt = 0; static float mv = 0; if (now - lookAt > 50) { float v = batteryMv(); mv = now - lookAt > 1000 ? v : mv * .9f + v * .1f; lookAt = now;      // averaged over half a second, like the cut-off does
      if (down && mv < NOTALK_MV && !digitalRead(PIN_VBUS) && sound.recording()) { sound.stop(); tellUser("Battery too low to talk"); } }
    if (!sound.recording()) { while (sound.get(f)) if (!asClip) node->talkFrame(speech::Quality(f.q), f.d, f.quiet); else if (kept && n + 13 <= (size_t)msg::MAX_CLIP) { memcpy(kept + n, f.d, 13); n += 13; } mine = false; if (!asClip) node->talkStop(); else if (n < 6 * 13) tellUser("Hold Talk while you speak"); else if (!node->sendClip(to, kept, n)) tellUser("Could not send it"); }
  }
  if (node->talkEnd != endWas) { endWas = node->talkEnd; if (endWas == msg::Node::TOO_FAR) tellUser("They did not hear all of it"); }
  if (node->clipState != clipWas) { clipWas = node->clipState; if (clipWas == msg::ARRIVED) tellUser("Voice message arrived"); else if (clipWas == msg::FAILED) tellUser("Voice message did not arrive"); }
  // what it says over the title
  char b[40] = {0}; uint8_t kind = 2; auto name = [](uint32_t k) { msg::Contact* c = node->find(k); return c && c->name[0] ? c->name : "them"; };
  if (mine && asClip) { snprintf(b, sizeof b, "Recording, %lu s", (unsigned long)(now - startAt) / 1000); kind = 0; }
  else if (mine) { snprintf(b, sizeof b, node->talking == msg::Node::LIVE ? "Talking to %s" : "Speak, reaching %s", name(to)); kind = 0; }
  else if (node->talkFrom || (sound.playing() && sound.in.on)) { snprintf(b, sizeof b, "%s is talking", name(ui->lastTalk)); kind = 1; }
  else if (sound.playing()) snprintf(b, sizeof b, "Playing");
  else if (wifi.on) { if (wifi.got) snprintf(b, sizeof b, "New map, %lu tiles", (unsigned long)wifi.got / 10 * 10); else strcpy(b, "Waiting for a map"); }
  else if (node->busyTalking()) snprintf(b, sizeof b, node->clipState >= msg::CALLING && node->clipState <= msg::SENDING_FAR ? "Sending voice message" : "Sending the last words");
  else if (node->sought()) snprintf(b, sizeof b, "%s is looking for you", name(node->soughtBy));
  else if (news[0] && (int32_t)(now - newsAt) < 4000) strlcpy(b, news, sizeof b); else news[0] = 0;
  if (strcmp(b, ui->banner)) { strlcpy(ui->banner, b, sizeof ui->banner); ui->bannerKind = kind; node->changed++; }
  sound.volume = ui->look.quiet ? 15 : node->volume; if (sound.playing()) usedAt = now;
}

#if BOARD >= 18
// Resistive touch has to learn once where the panel sits. Hold a finger still on the screen for 15 seconds to do it again.
Calibrate learn;
void loadTouch() { Calib c; File f = LittleFS.open("/touch.bin", "r"); bool ok = f && f.read((uint8_t*)&c, sizeof c) == sizeof c && c.good(); if (f) f.close(); if (ok) screen.calib = c; else learn.start(millis()); }
void saveTouch() { File f = LittleFS.open("/touch.new", "w"); if (!f) return; bool ok = f.write((const uint8_t*)&screen.calib, sizeof(Calib)) == sizeof(Calib); f.close(); if (ok) LittleFS.rename("/touch.new", "/touch.bin"); }
#endif
// Is the memory card still there? On board v18 it can be taken out while the Hail is on. Asking the file system for its main folder also asks the card.
void cardGone() { SD.end(); sdOk = false; ui->cardOk = false; ui->mapsChanged(); node->changed++; }
void watchCard(uint32_t now) {
#if BOARD >= 18
  if (ui->cardOk && !sdOk) cardGone();
  static uint32_t at = 0; if (!partsOn || wifi.on || now - at < (sdOk ? 2000u : 5000u) || (int32_t)(now - usedAt) < 2000 || !awake || sound.playing() || sound.recording()) return; at = now;      // looking for a card can take half a second
  if (sdOk) { File d = SD.open("/"); bool ok = d; if (d) d.close(); if (!ok) cardGone(); }
  else if (SD.begin(PIN_SD_CS, lcdSpi, 20000000)) { sdOk = ui->cardOk = true; ui->mapsChanged(); node->changed++; } else SD.end();
#endif
}
bool screenThere() { for (int i = 0; i < 6; i++) { Wire.beginTransmission(Screen::TOUCH); if (!Wire.endTransmission()) return true; delay(60); } return false; }   // its touch chip answers
void startBt() { char s[24] = "Hail "; msg::numberText(node->number, s + 5); if (!bt.begin(s)) Serial.println("Bluetooth did not start"); }

// For the first power-up: what answers and what does not, over USB. Ten seconds after the start, and again when a key is typed in the serial monitor.
uint32_t gpsBytes = 0;
void check(uint32_t now) {
  auto there = [](uint8_t a) { Wire.beginTransmission(a); return !Wire.endTransmission(); }; auto say = [](const char* what, bool good, const char* more = "") { Serial.printf("  %-11s %s%s%s\n", what, good ? "ok" : "NOT FOUND", *more ? ", " : "", more); }; char s[180];
  Serial.printf("Parts check, software %s\n", phone->version); snprintf(s, sizeof s, "%lu packets sent, %lu search calls, last one heard %d Hz off, receiver %s, power lowered %d times for the battery", (unsigned long)radio.link.packets, (unsigned long)radio.link.probes, radio.hz, radio.calibrated ? "calibrated" : "NOT calibrated", radio.ease.times); say("radio", radio.ok, radio.ok ? s : "");
  if (partsOn) {
    say("touch", there(Screen::TOUCH), bigScreen ? "4 inch screen in use" : "small test screen in use");
#if BOARD < 18
    say("compass", there(0x2C));
#else
    snprintf(s, sizeof s, "x %.2f, y %.2f, z %.2f g. Upright: x is 1. %lu steps", sensor.x, sensor.y, sensor.z, (unsigned long)steady.steps); say("motion", sensor.ok, sensor.ok ? s : " (boards before draft 14 do not have it)");
#endif
    snprintf(s, sizeof s, "%lu MB", (unsigned long)(sdOk ? SD.cardSize() >> 20 : 0)); say("memory card", sdOk, sdOk ? s : "");
    snprintf(s, sizeof s, "%lu characters, %d satellites, %s", (unsigned long)gpsBytes, gps.sats, gps.ok ? "position found" : "no position yet"); say("GPS", gpsBytes > 0, gpsBytes ? s : "");
#if BOARD >= 18
    Serial.printf("  GPS chip    %s\n", ublox.found ? "u-blox, ten positions a second" : "no u-blox chip on the wires, so the older module (before draft 15)"); snprintf(s, sizeof s, "%.3f gauss, %s, you face %.0f degrees. Around Toronto it is .53", sqrtf(magnet.x * magnet.x + magnet.y * magnet.y + magnet.z * magnet.z), compass.own.ok() ? "set up" : "not set up yet", ui->facing); say("compass", magnet.ok, magnet.ok ? s : " (boards before draft 16 do not have it)");
#endif
  } else Serial.println("  screen, card and GPS are switched off in standby. Press the power button and try again");
  say("sound", sound.ready); if (bt.connected) snprintf(s, sizeof s, "a phone is connected, %d dBm%s", bt.rssi, bt.far ? ", long distance mode" : ""); else snprintf(s, sizeof s, "waiting for a phone"); say("Bluetooth", bt.up, bt.up ? s : "");
  Serial.printf("  battery     %.2f V, about %d%%, USB power %s\n  buttons     power %s, talk %s\n  memory      %lu kB free (at least %lu so far, largest piece %lu), %lu kB large memory free, stacks at least %u and %u bytes free\n  running     %lu s\n", volts, ui->battery, digitalRead(PIN_VBUS) ? "yes" : "no", digitalRead(PIN_POWER) ? "up" : "PRESSED", digitalRead(PIN_TALK) ? "up" : "PRESSED", (unsigned long)ESP.getFreeHeap() / 1024, (unsigned long)ESP.getMinFreeHeap() / 1024, (unsigned long)ESP.getMaxAllocHeap() / 1024, (unsigned long)ESP.getFreePsram() / 1024, (unsigned)uxTaskGetStackHighWaterMark(nullptr), radio.task ? (unsigned)uxTaskGetStackHighWaterMark(radio.task) : 0u, (unsigned long)now / 1000);
}

// The time that all Hails in range share, kept in the memory that survives a restart and being switched off, next to the slow clock that goes on running.
// With it the first text after a short break finds the others in a few seconds, instead of searching for minutes when there is no GPS.
RTC_NOINIT_ATTR struct { int64_t net, slow; uint32_t check; } kept;
static void keepTime(bool starting) {
  auto sum = [] { return (uint32_t)kept.net * 2654435761u ^ (uint32_t)(kept.net >> 32) ^ (uint32_t)kept.slow * 40503u ^ (uint32_t)(kept.slow >> 32) ^ 0x4861u; };
  timeval v; gettimeofday(&v, nullptr); int64_t slow = (int64_t)v.tv_sec * 1000 + v.tv_usec / 1000;
  if (starting) { int64_t off = slow - kept.slow; if (kept.check == sum() && off >= 0 && off < 1500000) radio.with([&](hop::Link& l) { l.resume(millis(), kept.net + off, off); }); return; }
  radio.with([&](hop::Link& l) { kept.net = l.net(); }); kept.slow = slow; kept.check = sum();
}
void setup() {
  Serial.begin(115200);
  pinMode(PIN_PER_EN, OUTPUT); digitalWrite(PIN_PER_EN, LOW); pinMode(PIN_VIB, OUTPUT); digitalWrite(PIN_VIB, LOW); pinMode(PIN_AMP_EN, OUTPUT); digitalWrite(PIN_AMP_EN, LOW);
#if BOARD >= 18
  pinMode(PIN_TORCH, OUTPUT); digitalWrite(PIN_TORCH, LOW);
#else
  pinMode(PIN_BAY_ON, OUTPUT); digitalWrite(PIN_BAY_ON, LOW);
#endif
  pinMode(PIN_POWER, INPUT_PULLUP); pinMode(PIN_TALK, INPUT_PULLUP); pinMode(PIN_VBUS, INPUT); pinMode(PIN_SD_CS, OUTPUT); digitalWrite(PIN_SD_CS, HIGH);
  if (!(pixels = (uint16_t*)ps_malloc(W * H * 2))) { while (true) { Serial.println("No PSRAM: choose PSRAM: OPI PSRAM in the Tools menu (N16R8 module)."); delay(2000); } }
  xTaskCreatePinnedToCore([](void*) { uint32_t t = millis(); squeeze::learn(); Serial.printf("Learned to compress texts in %lu ms\n", (unsigned long)(millis() - t)); vTaskDelete(nullptr); }, "learn", 8192, nullptr, 1, nullptr, 0);
  sound.begin(); lcdSpi.begin(PIN_LCD_SCK, PIN_LCD_MISO, PIN_LCD_MOSI, -1); screen.begin(); motionOn(); sdOk = SD.begin(PIN_SD_CS, lcdSpi, 20000000); LittleFS.begin(true, "/littlefs", 5, "ffat"); keeper.begin();
#if BOARD >= 18
  { Magnet m; File f = LittleFS.open("/magnet.bin", "r"); if (f) { if (f.read((uint8_t*)&m, sizeof m) == sizeof m && m.ok()) compass.own = m; f.close(); } }
#endif
  if (!(bigScreen = screenThere())) oled.begin();
#if BOARD >= 18
  if (bigScreen) loadTouch();
#endif
  batteryMv(); Serial1.setRxBufferSize(1024); Serial1.begin(9600, SERIAL_8N1, PIN_GPS_TX, -1); bool r = radio.begin(); delay(30); keepTime(true);
  uint64_t mac = ESP.getEfuseMac(); node = new (ps_malloc(sizeof(msg::Node))) msg::Node(machine); ui = new (ps_malloc(sizeof(Ui))) Ui(*node, machine, machine, pixels);
  { uint32_t r[16]; bootloader_random_enable(); for (uint32_t& x : r) { delay(1); x = esp_random(); } bootloader_random_disable(); node->stir(r, sizeof r); node->stir(&mac, sizeof mac); }      // true noise for the keys, before the Bluetooth radio runs
  machine.netSeconds = 0; machine.netAt = millis(); node->begin((uint16_t)(mac >> 32 ^ mac >> 16 ^ mac)); keeper.settle();      // the numbers of the packets to come have to be reserved before the first one goes out
  ui->radioOk = r; ui->cardOk = sdOk; ui->goTo(43.6532, -79.3832, 12); ui->begin(); ui->lamp = BOARD >= 18;
#if BOARD >= 18
  ui->motion = sensor.ok;
#endif
  screen.light(ui->look.pwm());
  phone = new (ps_malloc(sizeof(msg::Phone))) msg::Phone(*node, machine); phone->version = "18"; phone->radioOk = r; startBt();
  char n[12]; msg::numberText(node->number, n); Serial.printf("Hail 915 %s, radio %s, map card %s\n", n, r ? "ok" : "NOT FOUND", sdOk ? "ok" : "missing");
}

// The time line arrives a little after the second it names. The least delayed of the last 16 is the best one.
// GPS_LAG is a guess at that smallest delay. It is the same in every Hail with the same GPS chip, so an error in it does not matter between them. The u-blox chip is much quicker (also a guess).
void gpsClock() {
  int GPS_LAG = 350; static int64_t s[16];
#if BOARD >= 18
  if (ublox.found) GPS_LAG = 70;
#endif
  static int n = 0; static uint32_t last = 0; uint32_t at = millis(); if (at - last > 5000) n = 0; last = at; s[n++ % 16] = (int64_t)gps.epoch * 1000 - at; if (n < 3) return;
  int64_t best = s[0]; for (int i = 1; i < min(n, 16); i++) best = max(best, s[i]);
  radio.with([&](hop::Link& l) { l.gpsTime(at, (uint64_t)(best + at + GPS_LAG)); });
}

// Screen, SD card and GPS lose their power in standby, so they start afresh.
void parts(bool on) {
  partsOn = on;
  if (!on) { screen.light(0); SD.end(); sdOk = false; digitalWrite(PIN_SD_CS, LOW); digitalWrite(PIN_LCD_CS, LOW); digitalWrite(PIN_PER_EN, HIGH); return; }
  digitalWrite(PIN_SD_CS, HIGH); digitalWrite(PIN_LCD_CS, HIGH); digitalWrite(PIN_PER_EN, LOW); delay(30); screen.begin(); motionOn(); if (!bigScreen) oled.begin(); sdOk = SD.begin(PIN_SD_CS, lcdSpi, 20000000); ui->cardOk = sdOk; node->changed++;
}
// After three minutes without use: tell friends the channel to wake us on, then sleep until a call, a button or the next retry.
void standby() {
  bool idle = false, busy = (bt.connected && !bt.ready()) || awake || ui->torch || sound.playing() || sound.recording() || wifi.on || !radio.ok || digitalRead(PIN_VBUS) || ui->look.noTrail == 2;             // not while pairing or charging
  if (!phone->mayStandby(busy) || busy) return;                                                                // a phone gets a warning 30 s before
  radio.with([&](hop::Link& l) { idle = !l.busy(); }); if (!idle || !node->readyToSleep()) return;
  bt.end(); phone->closed(); ui->phone = false;                                                                                   // it cannot run while the ESP32 sleeps
  if (partsOn) { parts(false); node->fix.ok = false; gps.ok = false; }
  keeper.settle(); static Radio::Packet in; auto why = radio.standby(node->wakeCh, msg::Node::homeChannel(node->number), node->sleepFor(), in, [](const uint8_t* p, size_t n, uint32_t sentAt) { return node->wakesMe(p, n, sentAt); });
  radio.with([&](hop::Link& l) { machine.netAt = millis(); machine.netSeconds = l.net() / 1000; });                  // a call has set our clock
  node->wokeUp(why != Radio::TIME_UP); if (why == Radio::TIME_UP) return;                                            // only a retry: leave the screen and GPS off
  parts(true);
  if (why == Radio::CALL) node->received(in.d, in.n, in.rssi, in.mode); else { while (!digitalRead(powerPin())) delay(10); wake(true); }
}

// Bytes between the app and the Hail, one piece at a time.
void phoneLink(uint32_t now) {
  static bool was = false; static uint8_t b[512]; static int32_t code = -1; static uint32_t named = 0;
  if (!bt.up) { static uint32_t tried = 0; if (partsOn && (!tried || now - tried > 3000)) { tried = mark(now); startBt(); } if (bt.up) tried = 0; named = node->number; return; }
  if (named != node->number && !bt.connected) { bt.end(); startBt(); named = node->number; }                     // a new number: a new name on the air
  bt.tick(); bool is = bt.ready(); if (is != was) { was = is; if (is) phone->opened(); else phone->closed(); ui->phone = is; node->changed++; }
  if (code != bt.code) { code = bt.code; ui->code = code; node->changed++; if (code >= 0) { Serial.printf("Pairing code: %06ld\n", (long)code); wake(true); } }
  phone->battery = ui->battery; phone->charging = ui->charging; phone->satellites = ui->satellites; phone->cardOk = ui->cardOk;
  for (size_t n; (is || !bt.connected) && (n = bt.get(b, sizeof b));) phone->feed(b, n);     // left alone until the line above knows the phone is there
  if (bt.canSend()) if (size_t n = phone->take(b, bt.room())) bt.send(b, n);
}

void loop() {
  uint32_t now = millis(); static uint8_t buf[256];
  static Radio::Packet in; while (radio.get(in)) node->received(in.d, in.n, in.rssi, in.mode);
  static uint32_t keptAt = 0; if (now - keptAt > 1000) { keptAt = now; keepTime(false); }
  radio.with([&](hop::Link& l) { machine.netAt = millis(); machine.netSeconds = l.net() / 1000; node->names(l.me); l.home = msg::Node::homeChannel(node->number); l.friendsN = node->homes(l.friendAt, 6); l.dozingN = node->dozing(l.dozing, 2); static uint32_t fixed = 0; if (fixed != l.fixes) { fixed = l.fixes; node->beingRepaired(); } if (node->dropCall) { node->dropCall = false; l.dropCall(); } static uint32_t meets = 0; if (meets != l.meets) { meets = l.meets; node->met(); } l.voice(node->voiceMode(), node->voiceShared()); static uint32_t looked = 0; if (looked != node->searches) { looked = node->searches; l.search(); } 
    l.earClear(node->earClear()); l.clearOut = node->nextClear(); if (l.wantsBurst()) { uint8_t how; while (size_t n = node->nextTalk(buf, how)) l.addBurst(buf, n, hop::Speed(how)); }
    if (node->urgent()) l.dropReply();
    if (l.wantsReply()) if (size_t n = node->nextReply(buf)) l.offerReply(buf, n, hop::Speed(node->mode));
    if (l.wantsPacket()) if (size_t n = node->nextPacket(buf)) { if (node->mode == msg::M_CALL) l.wakeCall(node->callCh, buf, n); else { memcpy(l.ackTag, node->answerTag, 2); l.ackSealed = node->answerSealed; l.offer(buf, n, hop::Speed(node->mode), node->answer, node->twice); } } });
  while (Serial1.available()) if (gpsBytes++, gps.feed(Serial1.read())) {
    if (gps.ok || !phone->phoneFix.ok) gpsAt = now; if (gps.ok) clockAt = now; if (gps.ok && gps.epoch && !gps.ms) gpsClock(); msg::Fix f; f.ok = gps.ok; f.lat = gps.lat; f.lon = gps.lon; static float speed = 0; speed = gps.ok ? speed + (gps.kmh - speed) * (gps.ms || speed == 0 ? .2f : .5f) : 0; f.kmh = min(255.0f, speed + .5f);      // ten a second: over half a second or so
#if BOARD >= 18
    if (gps.ok) ublox.speed(now, gps.kmh); if (gps.ok) compass.where(gps.lat / 1e7, gps.lon / 1e7, gps.epoch ? 1970 + gps.epoch / 31556952. : 2027);
    if (sensor.ok) { f.ok = steady.gps(now, gps.ok, gps.lat, gps.lon, gps.kmh, gps.course, gps.hdop, gps.err); if (f.ok) { f.lat = steady.lat(); f.lon = steady.lon(); if (steady.lost || (steady.rides < 3 && steady.drift <= .5f && !steady.walking(now))) f.kmh = 0; } if (steady.lost && phone->phoneFix.ok && now - phone->phoneFixAt < 60000) f.ok = false; ui->bySteps = f.ok && steady.lost; }
#endif
    f.battery = ui->battery; static msg::Fix shown; if (!f.ok && phone->phoneFix.ok && now - phone->phoneFixAt < 60000) f = node->fix; node->setFix(f); ui->satellites = gps.sats;
    if (f.ok != shown.ok || msg::metres(f, shown) > 5) { shown = f; node->changed++; }
    if (awake) ui->moved();
  }
#if BOARD >= 18
  if (partsOn) ublox.loop(now, gps.lines);
#endif
  if (node->fix.ok && now - gpsAt > 10000 && !(phone->phoneFix.ok && now - phone->phoneFixAt < 60000)) { node->fix.ok = false; node->changed++; }
  static uint32_t placeAt = 0; bool lent = phone->phoneFix.ok && now - phone->phoneFixAt < 60000;                  // no GPS here: use the phone's position
  if (lent && !gps.ok && placeAt != phone->phoneFixAt) { placeAt = phone->phoneFixAt; msg::Fix f = phone->phoneFix; f.battery = ui->battery; node->setFix(f); node->changed++; }
  phoneLink(now);
  // maps from the phone
  static bool asked = false; if (asked != phone->wifiAsked) { asked = phone->wifiAsked; if (asked) { char n[12]; msg::numberText(node->number, n); wifi.card = sdOk; phone->wifi = wifi.begin(n) ? 1 : 2; phone->cardFree = wifi.freeMB(); phone->wifiPort = maps::PORT; phone->wifiName = wifi.name; phone->wifiPass = wifi.pass; phone->wifiKey = wifi.key; } else wifi.end(); }
  if (wifi.on) { wifi.loop(); static uint32_t shownAt = 0; if (wifi.changed && (now - shownAt > 3000 || !wifi.on)) { shownAt = now; wifi.changed = false; ui->mapsChanged(); } }
  if (phone->wifi == 1 && !wifi.on) { phone->wifi = 0; phone->wifiAsked = asked = false; ui->mapsChanged(); }
  ui->seek(); if (ui->finding() && awake) usedAt = now;      // the screen stays on while you look for somebody
  radio.chipDbm = node->soft() ? min(2, ui->look.drive()) : ui->look.drive(); node->loop(); talk(now);
  static bool checked = false; if ((!checked && now > 10000) || Serial.available()) { checked = true; while (Serial.available()) { static const uint32_t S[] = {20000000, 26700000, 40000000, 80000000}; int c = Serial.read(); if (c >= '1' && c <= '4') { screen.hz = S[c - '1']; screen.mirror.all = true; uint32_t t = micros(); screen.show(pixels); Serial.printf("Screen wire at %lu MHz: a whole picture takes %lu ms. Look for wrong dots\n", (unsigned long)S[c - '1'] / 1000000, (unsigned long)(micros() - t) / 1000); } else if (c == '5') { screen.rolls = !screen.rolls; Serial.printf("Lists move %s\n", screen.rolls ? "inside the screen's memory" : "by sending them again"); } } check(now); }
  static uint32_t logAt = 0; if (now - logAt > 30000) { logAt = now; radio.with([&](hop::Link& l) { int r = l.rank(); Serial.printf("radio: time from %s, %lu sent, %lu search calls, %lu late and %lu lost speech packets, %lu slow frames\n", r == 0 ? "GPS" : r < 200 ? "earlier GPS" : r == 200 ? "own guess" : "another unit", (unsigned long)l.packets, (unsigned long)l.probes, (unsigned long)l.burstsLate, (unsigned long)l.burstsLost, (unsigned long)sound.slow); }); Serial.printf("       noise %.1f dBm with the screen at rest, %.1f while it gets a picture (%ld and %ld looks)\n", radio.looks[0] ? radio.loud[0] / (double)radio.looks[0] : 0., radio.looks[1] ? radio.loud[1] / (double)radio.looks[1] : 0., radio.looks[0], radio.looks[1]); }
  static uint32_t batAt = 0; if (now - batAt > 5000 || !batAt) { batAt = mark(now); ui->battery = batteryPercent(); radio.checkBattery(volts * 1000); memcpy(ui->noise, radio.noise, sizeof ui->noise); ui->mended = radio.link.rebuilt + radio.link.joined + radio.link.guessedAnswers; ui->charging = digitalRead(PIN_VBUS);
    static bool warned = false; if (ui->charging || ui->battery > 15) warned = false; else if (ui->battery <= 10 && !warned && awake && now > 15000) { warned = true; tellUser("Battery low, please charge"); } }
  if (machine.vibOff && (int32_t)(now - machine.vibOff) >= 0) { digitalWrite(PIN_VIB, LOW); machine.vibOff = 0; }
  static bool pw = true; static uint32_t pwAt = 0; bool p = digitalRead(powerPin());
  if (p != pw && now - pwAt > 30) { pwAt = now; pw = p; if (!p) { bool looking = awake && ui->unseen; ui->unseen = false; ui->noticed(); wake(looking || !awake); } }       // power button: screen on and off. When a text has just switched it on, the first press only says that you are there
  if (!pw && now - pwAt > 3000) { wifi.end(); screen.light(0); ui->torchOff(); torchLight(now); node->changed++; bt.end(); delay(1000); node->flush(); ui->keepNow(); keeper.settle(); while (!digitalRead(powerPin())) delay(10); digitalWrite(PIN_PER_EN, HIGH); keepTime(false); radio.end(); digitalWrite(PIN_RXEN, LOW); esp_sleep_enable_ext0_wakeup((gpio_num_t)powerPin(), 0); esp_deep_sleep_start(); }   // hold 3 s: off
  static uint32_t tAt = 0; if (bigScreen && partsOn && now - tAt >= 16) { tAt = now; int x, y, k = screen.touch(x, y); static bool eat = false;
#if BOARD >= 18
    if (glance && k >= 0) { if (k == 0 && lift.pz < -.4f) { glance = false; ui->unseen = false; ui->noticed(); usedAt = now; node->used(); node->changed++; } eat = k != 2; k = -1; }                // picked up: the first tap says that it is you and not a pocket
    if (k >= 0 && !awake) { eat = k != 2; k = -1; }                                                                // a pocket presses on this kind of screen too: only the buttons switch it on
    if (learn.on && k >= 0) { usedAt = now; node->used(); if (k == 2 && !eat && learn.up(now, screen.press.x, screen.press.y, screen.calib)) { saveTouch(); node->changed++; ui->mapsChanged(); } if (k == 2) eat = false; k = -1; }
    if (learn.late(now)) ui->mapsChanged();
    static uint32_t heldAt = 0; static int hx = 0, hy = 0; if (k == 0) { heldAt = now; hx = x; hy = y; } if (k == 1 && !eat) { if (abs(x - hx) + abs(y - hy) > 40) { heldAt = now; hx = x; hy = y; } else if (now - heldAt > 15000) { ui->letGo(); learn.start(now); eat = true; k = -1; } }
#endif
    if (k >= 0) { usedAt = now; node->used(); if (k == 0 && !awake) { eat = true; wake(true); } else if (!eat) ui->touch(k, x, y); if (k == 2) eat = false; } }
  static int waited = 0; int waiting = ui->waiting(); if (waiting > waited && !awake) { wake(true); ui->unseen = true; usedAt = now + 20000 - STAYS[ui->look.stay] * 1000; } if (waiting > waited && !bigScreen) machine.buzz(); waited = waiting;      // a text or a request: light the screen for 20 s, drawing it also buzzes
  torchLight(now); pickedUp(now);
  static int lightNow = -1; const bool white = ui->cover && !ui->lamp; const int stay = white ? 600000 : STAYS[ui->look.stay] * 1000, idle = (int32_t)(now - usedAt); int want = !awake ? -1 : white ? 255 : idle > stay - 6000 ? max(3, ui->look.pwm() / 3) : ui->look.pwm(); if (want != lightNow) { lightNow = want; if (want >= 0) screen.light(want); }      // it dims for a moment before it goes dark
  if (awake && idle > stay) {      // signed: wake() may have set usedAt a millisecond after this round began
    wake(false); ui->unseen = false; }
  // nobody touches it and nothing plays or loads: the processor can take it easy, also while the screen is on. The radio has its own task and does not notice
  static bool quick = true; bool hurry = (awake && (int32_t)(now - usedAt) < 2000) || wifi.on || sound.playing() || sound.recording(); hurry |= awake && ui->moving(); if (hurry != quick) { quick = hurry; setCpuFrequencyMhz(quick ? 240 : 80); } if (!quick) delay(5); else if (!wifi.on) delay(1);
  standby();
  watchCard(now);
#if BOARD >= 18
  if (bigScreen && learn.on) { if (awake && learn.changed) { learn.draw(pixels); screen.show(pixels); } return; }
#endif
  if (!awake) ui->behind();
  if (bigScreen) { if (awake) { static uint32_t movedAt = 0; if (ui->moving()) movedAt = now; if (ui->draw()) { radio.busy = true; screen.show(pixels, ui->top, ui->bottom, ui->roll); radio.busy = false; } screen.rate(ui->moving() || now - movedAt < 1500 || (int32_t)(now - usedAt) < 1500); } return; }
  static uint32_t smallSeen = 0, smallAt = 0; static bool lit = true; if (lit != awake) oled.on(lit = awake);
  if (awake && (smallSeen != node->changed || !smallAt) && now - smallAt > 200) { smallAt = mark(now); smallSeen = node->changed; static Gfx g(pixels); drawSmall(g, *node, ui->code, ui->phone, ui->radioOk, ui->banner); oled.show(pixels); }
}
