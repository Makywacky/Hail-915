// Messenger protocol: radio numbers, friends, texts, live positions. No encryption yet.
// Portable C++: the same code runs on the ESP32-S3, in the tests and in the browser demo.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace msg {

constexpr uint32_t ANYONE = 0xFFFFFF;
constexpr uint32_t NUMBER_MAX = 9999999;      // seven digits, shown as 123-4567
constexpr int MAX_CONTACTS = 32, MAX_MESSAGES = 150, MAX_NEARBY = 12, NAME_LEN = 16, TEXT_LEN = 160;
constexpr int MAX_SHARE = 8;                  // friends in one position packet
constexpr int CLIP_PART = 200, CLIP_PARTS = 32, MAX_CLIP = CLIP_PART * CLIP_PARTS;   // compressed voice, about 40 s at 1.3 kbit/s
constexpr int MAX_PACKET = 13 + 4 + CLIP_PART;
enum Clip : uint8_t { NO_CLIP, CALLING, SENDING_FAST, SENDING_FAR, ARRIVED, FAILED };

struct Hal {                                  // what the protocol needs from the machine it runs on
  virtual uint32_t ms() = 0;                  // milliseconds since start
  virtual uint32_t rnd() = 0;
  virtual uint32_t epoch() { return 0; }      // seconds since 1970 from GPS, 0 when unknown
  virtual void save(const void*, size_t) {}
  virtual size_t load(void*, size_t) { return 0; }
  virtual void clip(uint32_t from, const uint8_t*, size_t) {}   // a voice clip arrived, still compressed
  virtual ~Hal() {}
};

enum Type : uint8_t { HELLO = 1, WHO, REQUEST, ACCEPT, REMOVE, TEXT, ACK, POSITION, STOP, VOICE_ON, VOICE, VOICE_GOT };
enum Friend : uint8_t { NONE, ASKED, ASKS_ME, FRIENDS };
enum Sent : uint8_t { INCOMING, WAITING, DELIVERED };

struct Fix { int32_t lat = 0, lon = 0; uint8_t kmh = 0, battery = 0; bool ok = false; };  // degrees * 1e7

struct Contact {
  uint32_t number = 0;
  uint16_t device = 0;                        // which physical messenger last used this number
  char name[NAME_LEN + 1] = {0};              // what you call them
  bool renamed = false;                       // you chose the name, so theirs does not replace it
  Friend state = NONE;
  uint8_t unread = 0;
  // the rest starts fresh after a restart
  Fix pos; uint32_t posAt = 0, heardAt = 0; int16_t rssi = 0; bool heard = false, live = false;
  bool sharing = false; uint32_t shareUntil = 0;   // you share with them; 0 = until stopped
};
struct Message { uint32_t number; uint32_t epoch; uint16_t seq; Sent state; char text[TEXT_LEN + 1]; };
struct Nearby { uint32_t number; uint32_t at; int16_t rssi; char name[NAME_LEN + 1]; };

class Node {
 public:
  explicit Node(Hal& h) : hal(h) {}
  void begin(uint16_t deviceId);
  void loop();                                // call often

  // radio side
  size_t nextPacket(uint8_t* out);            // 0 = nothing to send. Call only when the channel is quiet
  void received(const uint8_t* p, size_t n, int rssi);

  bool fastPacket = false;                    // the packet nextPacket just made is for the fast mode
  bool voiceMode();                           // true: use the fast mode now
  bool voiceShared() const { return clipState == CALLING && callTries > 1; }

  // user side
  bool ready() const { return name[0] != 0; }
  void setName(const char* s);
  void newNumber();
  Contact* add(uint32_t number, const char* called = nullptr);   // makes the contact and asks them
  bool accept(uint32_t number);
  void remove(uint32_t number);               // also declines a request
  void rename(uint32_t number, const char* called);
  bool sendText(uint32_t number, const char* text);
  bool share(uint32_t number, uint32_t seconds);   // 0 = until stopped
  void stopSharing(uint32_t number);
  bool sendClip(uint32_t number, const uint8_t* p, size_t n);   // tries the fast mode, falls back to the far one
  int sharingWith() const;
  void setFix(const Fix& f) { fix = f; }
  void lookNearby();
  Contact* find(uint32_t number);
  void markRead(uint32_t number);

  char name[NAME_LEN + 1] = {0};
  uint32_t number = 0; uint16_t device = 0;
  bool visible = true, numberClash = false;
  Fix fix;
  Contact contacts[MAX_CONTACTS]; int nContacts = 0;
  Message messages[MAX_MESSAGES]; int nMessages = 0;
  Nearby nearby[MAX_NEARBY]; int nNearby = 0;
  uint32_t changed = 0;                       // goes up whenever something on screen may differ
  Clip clipState = NO_CLIP; uint32_t clipTo = 0;
  uint32_t searches = 0;                      // goes up when the user looks for others
  uint32_t sentPackets = 0, gotPackets = 0;

 private:
  struct Out { bool used = false; Type type; uint32_t to; uint16_t seq; uint8_t tries; uint32_t at; };
  static constexpr int OUT = 24;
  Hal& hal; Out out[OUT]; uint16_t seq = 1;
  uint32_t seenFrom[32] = {0}; uint16_t seenSeq[32] = {0}; uint8_t seenN = 0;
  uint32_t ackTo[8]; uint16_t ackSeq[8]; int nAck = 0;
  uint32_t helloAt = 0, posAtMs = 0, posGap = 9000; Fix lastSent; bool dirty = false; uint32_t dirtyAt = 0;
  uint8_t clipOut[MAX_CLIP], clipIn[MAX_CLIP]; size_t clipN = 0, inN = 0; uint16_t clipId = 0, inId = 0; uint32_t left = 0, round = 0, inGot = 0, inFrom = 0, clipAt = 0, fastUntil = 0, gotFor = 0; uint16_t gotId = 0; uint32_t gotMap = 0;
  uint8_t callTries = 0, rounds = 0, inParts = 0; bool fastOn = false, enterFast = false, inDone = false; uint32_t quietAt = 0;
  size_t clipPacket(uint8_t* o, uint32_t now); uint32_t noFastTo = 0, noFastUntil = 0; bool gotAny = false;
  void startRound() { round = 0; uint32_t l = left; for (int i = 0; i < 8 && l; i++) { round |= l & (0 - l); l &= l - 1; } }   // up to 8 parts, then wait for the list
  uint32_t t();
  void queue(Type ty, uint32_t to, uint16_t s = 0);
  void drop(Type ty, uint32_t to);
  bool duplicate(uint32_t from, uint16_t s);
  size_t head(uint8_t* o, Type ty, uint32_t to, uint16_t s);
  void addMessage(uint32_t n, uint16_t s, Sent st, const char* txt);
  Contact* make(uint32_t number);
  void touch(bool store = true) { changed++; if (store && !dirty) { dirty = true; dirtyAt = hal.ms(); } }
  void store(); void restore();
};

void numberText(uint32_t n, char* out);       // 1234567 -> "123-4567"
double metres(const Fix& a, const Fix& b);
double bearing(const Fix& a, const Fix& b);   // degrees from north
const char* compass8(double deg);

}  // namespace msg
