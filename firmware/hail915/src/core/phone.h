// The conversation between a Hail and the app on a phone. It only moves bytes, so Bluetooth, a cable or a test can carry it.
// Each frame: length 2 (of what follows), type 1, contents. Numbers are little-endian, texts are length 1 + UTF-8.
// Everything the app shows comes from the Hail, so the two can never disagree.
#pragma once
#include "node.h"

namespace msg {
constexpr uint8_t PHONE_VERSION = 1;
constexpr int PHONE_TEXT = 200, PHONE_FRAME = 2400;
enum FromHail : uint8_t { F_INFO = 1, F_CONTACTS = 2, F_MESSAGE = 3, F_NEARBY = 4, F_ANSWER = 5, F_SYNCED = 6, F_STANDBY = 7, F_WIFI = 8 };
enum FromPhone : uint8_t { P_HELLO = 1, P_NAME, P_ADD, P_ACCEPT, P_REMOVE, P_RENAME, P_TEXT, P_SHARE, P_STOP, P_READ, P_LOOK, P_VISIBLE, P_TIME, P_PLACE, P_STAY, P_RELAY, P_WIFI };

class Phone {
 public:
  Phone(Node& n, Hal& h) : me(n), hal(h) {}
  void opened() { on = true; hello = false; inN = outN = outAt = 0; answers = 0; infoAt = listAt = 0; warned = notice = false; }
  void closed() { on = false; hello = false; phoneFix.ok = false; warned = notice = false; }
  bool open() const { return on && hello; }
  void feed(const uint8_t* p, size_t n);      // bytes from the phone
  size_t take(uint8_t* to, size_t max);       // bytes for the phone, 0 = nothing now
  // Standby cuts the connection. The phone is warned first, and any use of either one calls it off. True: go ahead
  bool mayStandby(bool busy); uint32_t restAfter = STANDBY_AFTER, warnMs = 30000;
  // about the machine, shown in the app
  int battery = 0, satellites = 0; bool charging = false, radioOk = true, cardOk = true; const char* version = "";
  // Wi-Fi for maps: the phone asks, the machine switches it on and fills in the rest. wifi: 0 off, 1 on, 2 did not start
  bool wifiAsked = false; uint8_t wifi = 0; uint16_t wifiPort = 0; const char *wifiName = "", *wifiPass = "", *wifiKey = ""; uint32_t cardFree = 0;
  uint32_t epoch() const { return clock ? clock + (hal.ms() - clockAt) / 1000 : 0; }      // the phone's time, for a Hail without GPS
  Fix phoneFix; uint32_t phoneFixAt = 0;      // the phone's position, for a Hail without GPS
 private:
  Node& me; Hal& hal; bool on = false, hello = false;
  uint8_t in[PHONE_TEXT + 64]; size_t inN = 0; uint8_t out[PHONE_FRAME]; size_t outN = 0, outAt = 0;
  uint32_t clock = 0, clockAt = 0, infoAt = 0, listAt = 0, infoSum = 0, listSum = 0, nearSum = 0, wifiSum = 0, seen = 0; bool all = false, told = false;
  uint32_t have[MAX_MESSAGES]; int nHave = 0;  // fingerprints of the messages the phone has
  bool warned = false, notice = false; uint32_t warnedAt = 0, usedThen = 0;
  struct Answer { uint8_t cmd, ok; } answer[8]; int answers = 0;
  void frame(const uint8_t* p, size_t n); void next(); void say(uint8_t cmd, bool ok) { if (answers < 8) answer[answers++] = {cmd, ok}; }
  void u8(uint8_t v) { if (outN < sizeof out) out[outN++] = v; } void u16(uint16_t v) { u8(v); u8(v >> 8); } void u32(uint32_t v) { u16(v); u16(v >> 16); }
  void str(const char* s) { size_t n = strlen(s); u8(n); for (size_t i = 0; i < n; i++) u8(s[i]); }
  void start(uint8_t type) { outN = 2; outAt = 0; u8(type); } void end() { out[0] = outN - 2; out[1] = (outN - 2) >> 8; }
};
}  // namespace msg
