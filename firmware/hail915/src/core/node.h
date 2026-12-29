// Messenger protocol: radio numbers, friends, texts, live positions. No encryption yet.
// Mesh: whoever does not answer directly is tried through the other Hails. A MESH packet carries another packet up to MAX_HOPS further. Every Hail
// remembers whom it hears and through whom it heard others, so an answer goes straight back the same way and later texts take the known path.
// Without a known path everyone who hears it passes it on, but holds back when somebody else already did.
// Portable C++: the same code runs on the ESP32-S3, in the tests and in the browser demo.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "talk.h"

namespace msg {

constexpr uint32_t ANYONE = 0xFFFFFF;
constexpr uint32_t NUMBER_MAX = 9999999;      // seven digits, shown as 123-4567
constexpr int MAX_CONTACTS = 32, MAX_MESSAGES = 150, MAX_NEARBY = 12, NAME_LEN = 16, TEXT_LEN = 160;
constexpr int WAKE_CHANNELS = 50; constexpr uint32_t STANDBY_AFTER = 180000;   // ms without use
constexpr int MAX_SHARE = 8;                  // friends in one position packet
constexpr int CLIP_PART = 200, CLIP_PARTS = 32, MAX_CLIP = CLIP_PART * CLIP_PARTS;   // compressed voice, about 40 s at 1.3 kbit/s
constexpr int MAX_HOPS = 6;                   // how many others may pass a packet on
constexpr int TALK_FULL = 14 + 5 + FAR_FRAMES * 13 + 9;       // the largest live speech packet
constexpr int MAX_PACKET = TALK_FULL;
enum Clip : uint8_t { NO_CLIP, CALLING, SENDING_FAST, SENDING_FAR, ARRIVED, FAILED };

struct Hal {                                  // what the protocol needs from the machine it runs on
  virtual uint32_t ms() = 0;                  // milliseconds since start
  virtual uint32_t rnd() = 0;
  virtual uint32_t epoch() { return 0; }      // seconds since 1970 from GPS, 0 when unknown
  virtual void save(const void*, size_t) {}
  virtual size_t load(void*, size_t) { return 0; }
  virtual void clip(uint32_t from, const uint8_t*, size_t) {}   // a voice clip arrived, still compressed. It is also a message, with number from and seq lastClip
  virtual void hear(uint32_t from) {}         // a friend starts to talk
  virtual void sound(Quality, uint16_t at, const uint8_t*) {}      // one frame of it, at in units of 20 ms
  virtual void hearEnd() {}
  virtual ~Hal() {}
};

enum Type : uint8_t { TALK = 0, HELLO = 1, WHO, REQUEST, ACCEPT, REMOVE, TEXT, ACK, POSITION, STOP, VOICE_ON, VOICE, VOICE_GOT, WAKE, SLEEPING, MESH };
enum Mode : uint8_t { M_FAR = 0, M_FAST = 1, M_LONG = 2, M_CALL = 3 };   // same order as the radio's modes; M_CALL = wake burst, then this packet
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
  uint8_t wakeCh = 255, calls = 0; bool asleep = false, calling = false;   // the channel they said they can be woken on
  uint8_t hops = 0; uint32_t meshAt = 0;      // how many others passed on what we last got from them, and when that was
  uint32_t lastSeen() const { return !heard ? meshAt : meshAt && (int32_t)(meshAt - heardAt) > 0 ? meshAt : heardAt; }     // 0 = never
  bool sharing = false; uint32_t shareUntil = 0;   // you share with them; 0 = until stopped
};
constexpr char VOICE_MARK = 14;              // a message text that starts with this is a voice message. Text from others can never contain it
struct Message { uint32_t number; uint32_t epoch; uint16_t seq; Sent state; char text[TEXT_LEN + 1]; bool voice() const { return text[0] == VOICE_MARK; } const char* shown() const { return text + voice(); } };
struct Nearby { uint32_t number; uint32_t at; int16_t rssi; char name[NAME_LEN + 1]; };

class Node {
 public:
  explicit Node(Hal& h) : hal(h) {}
  void begin(uint16_t deviceId);
  void loop();                                // call often

  // radio side
  void beingRepaired();                       // a friend has most of our last packet and is fetching the rest: do not send it again yet
  size_t nextReply(uint8_t* out);             // answers. Ask for these first
  size_t nextPacket(uint8_t* out);            // 0 = nothing to send. Call only when the channel is quiet
  void received(const uint8_t* p, size_t n, int rssi, uint8_t mode = M_FAR);

  static constexpr int MAX_TWICE = 130;        // longer texts (over 116 letters) go out once: two copies would need too many channels
  bool answer = false; bool twice = false;                        // the packet nextPacket just made is for one person, who will answer
  uint8_t mode = M_FAR, callCh = 0;           // how to send the packet nextPacket just made, and for M_CALL on which wake channel
  bool voiceMode();                           // true: use the fast mode now
  bool voiceShared() const { return (clipState == CALLING || talking == REACHING) && callTries > 1; }

  // standby
  uint8_t wakeCh = 0;                         // where we can be woken. Told in every packet, new after each standby
  static uint8_t homeChannel(uint32_t number) { return (number * 2654435761u >> 8) % WAKE_CHANNELS; }   // spare one, for friends who missed the last one
  void newWakeChannel();
  void used() { usedAt = t(); saidNight = false; }
  uint32_t lastUse() const { return usedAt; }
  bool restful(uint32_t after);               // unused for this long, and nothing going on
  bool readyToSleep(uint32_t after = STANDBY_AFTER);   // says good night first, then true
  uint32_t sleepFor();                        // ms until something has to be tried again
  void wokeUp(bool byPerson);
  bool wakesMe(const uint8_t* p, size_t n);   // is this call for us, from someone we know?

  // user side
  bool ready() const { return name[0] != 0; }
  void setName(const char* s);
  void newNumber();
  Contact* make_(uint32_t n) { return make(n); } uint32_t t_() { return t(); }       // for the tests
  Contact* add(uint32_t number, const char* called = nullptr);   // makes the contact and asks them
  bool accept(uint32_t number);
  void remove(uint32_t number);               // also declines a request
  void rename(uint32_t number, const char* called);
  bool sendText(uint32_t number, const char* text);
  bool share(uint32_t number, uint32_t seconds);   // 0 = until stopped
  void stopSharing(uint32_t number);
  bool sendClip(uint32_t number, const uint8_t* p, size_t n);   // tries the fast mode, falls back to the far one
  // Live speech: talkStart, then a talkFrame for everything recorded with quality(), then talkStop. If the friend does not hear it live, it goes out as a clip.
  enum Talk : uint8_t { SILENT, REACHING, LIVE, CHECKING }; Talk talking = SILENT; uint32_t talkTo = 0, talkFrom = 0;    // talkFrom: who we are listening to
  enum TalkEnd : uint8_t { NOT_YET, HEARD, AS_CLIP, TOO_FAR } talkEnd = NOT_YET;
  bool talkStart(uint32_t number); void talkFrame(Quality q, const uint8_t* d, bool quiet = false); void talkStop(); Quality quality();
  bool busyTalking() const { return talking != SILENT || clipState == CALLING || clipState == SENDING_FAST || clipState == SENDING_FAR; }
  size_t nextTalk(uint8_t* out, uint8_t& how);  // the packets of one burst, one by one until 0. how: 1 FAST, 3 CLEAR
  bool nextClear() { return said.n && said.at(0).q; }
  bool urgent() { bool u = hurry; hurry = false; return u; }     // forget the answer that still waits in the radio, ours is more important
  bool earClear() const { return talkFrom && ear; }
  int sharingWith() const;
  void setFix(const Fix& f) { fix = f; }
  void lookNearby();
  Contact* find(uint32_t number);
  void markRead(uint32_t number);

  char name[NAME_LEN + 1] = {0};
  uint32_t number = 0; uint16_t device = 0;
  bool visible = true, numberClash = false;
  uint8_t relay = 1; uint32_t passedOn = 0;   // for others: 0 nothing, 1 pass on, 2 pass on and never go to standby for it
  void setRelay(uint8_t v) { relay = v > 2 ? 1 : v; touch(); }
  bool rightHand = false;                     // true: Talk and Power swap places, for holding it in the right hand
  void setRightHand(bool v) { rightHand = v; touch(); }
  uint8_t clipMode = 0, volume = 0;           // the Talk button: 0 walkie-talkie, 1 voice message. volume: 0 loud, 1 middle, 2 quiet
  void setClipMode(uint8_t v) { clipMode = v & 1; touch(); } void setVolume(uint8_t v) { volume = v % 3; touch(); } uint16_t lastClip = 0;
  Fix fix;
  Contact contacts[MAX_CONTACTS]; int nContacts = 0;
  Message messages[MAX_MESSAGES]; int nMessages = 0;
  Nearby nearby[MAX_NEARBY]; int nNearby = 0;
  uint32_t changed = 0;                       // goes up whenever something on screen may differ
  Clip clipState = NO_CLIP; uint32_t clipTo = 0;
  uint32_t searches = 0;                      // goes up when the user looks for others
  uint32_t sentPackets = 0, gotPackets = 0;

 private:
  Outgoing said; bool pressed = false, saidEnd = false, keepable = true, wantClear = false; uint8_t talkId = 0; uint32_t wantAt = 0, reportAt = 0, talkAt = 0, wantFrom = 0; int endsLeft = 0, liveFrames = 0, burstK = -1, burstPackets = 0, burstFrames = 0; uint8_t parity[CLEAR_FRAMES * 45];
  uint32_t tellClearAt = 0; bool ended = false, hurry = false, ear = false, gotEnd = false; uint8_t hearId = 0, lastHearId = 0; uint32_t heardTalk = 0, flipAt = 0, toldAt = 0, lastHearFrom = 0, lastHearAt = 0, noClearUntil = 0, expectAt = 0; uint16_t endAt = 0; uint32_t gotUnits = 0, hadUnits = 0; uint16_t hadAt = 0; int16_t talkRssi = -128; int tellAgain = 0; uint32_t tellTo = 0, tellAt = 0; uint8_t tellId = 0, tellPct = 0, tellWant = 0;
  uint8_t part[CLEAR_PACKETS + 1][CLEAR_FRAMES * 45]; uint8_t partHave = 0; uint16_t partAt = 0; uint8_t partTotal = 0;
  void talkLoop(uint32_t now); void talkIn(const uint8_t* p, size_t n, int rssi, bool torn); void talkGot(const uint8_t* b); void hearFrames(Quality q, uint16_t at, const uint8_t* d, int k); void hearStop(uint32_t now); void toClip(); uint32_t wakeAt_ = 0, talkWait = 0, lastTalkTo = 0; bool callFirst(const Contact* c, uint32_t now);
  bool near(const Contact* c); uint8_t pick(const Contact* c, int tries);
  uint32_t clipWait = 0;
  int lastTry = -1; int lastOut = -1; uint32_t lastWait = 0;     // the try that was handed over last. Its waiting time starts when it has left
  uint32_t usedAt = 0, strangerAt = 0; bool saidNight = false;
  // mesh
  struct Near { uint32_t number = 0, at = 0; int16_t rssi = 0; uint8_t wakeCh = 255, calls = 0, missed = 0; bool asleep = false; } nears[24];        // heard directly
  struct Path { uint32_t dest = 0, via = 0, at = 0; uint8_t hops = 0; } paths[24];                                                    // heard through someone
  struct Seen { uint32_t from = 0, to = 0, at = 0, passedAt = 0; uint16_t seq = 0; uint8_t type = 0; bool done = false; } seenM[32]; uint8_t seenMN = 0;
  struct Pass { bool used = false, called = false; Type type; uint32_t from, to, before, next, at; uint16_t dev, seq; uint8_t hops, tries, others, how, n; uint8_t d[TEXT_LEN]; } pass[8];
  struct Back { uint32_t to, from, next; uint16_t seq; uint8_t hops, how; } back[8]; int nBack = 0;                                    // answers on their way back
  uint32_t viaNow = 0; uint8_t hopsNow = 0; uint32_t meshPosAt = 0; uint8_t meshPos = 0, turn = 0; int lastPass = -1;
  Near* nearOf(uint32_t n) { for (Near& x : nears) if (x.number == n) return &x; return nullptr; }
  void heardFrom(uint32_t n, int rssi, uint8_t ch, bool night); void learn(uint32_t dest, uint32_t via, uint8_t hops);
  bool direct(uint32_t n, uint32_t within) { Near* x = nearOf(n); return x && t() - x->at < within; }
  bool company(uint32_t except, uint32_t within); uint32_t nextHop(uint32_t dest, uint32_t not1, uint32_t not2, int tries, bool& known);
  Seen* seenId(uint32_t from, uint32_t to, uint16_t s, uint8_t ty, bool make);
  size_t meshHead(uint8_t* o, Type ty, uint8_t hops, uint32_t to, uint32_t from, uint16_t dev, uint16_t s, uint32_t next);
  void meshIn(const uint8_t* p, size_t n, int rssi, uint8_t how); void arrivedAt(uint32_t from, uint32_t to, uint16_t s); void sendBack(uint32_t to, uint32_t from, uint16_t s, uint8_t hops, uint8_t how);
  size_t passPacket(uint8_t* o, Pass& x, uint32_t now); uint8_t modeTo(uint32_t n, int tries); bool mustCall(uint32_t n);
  void silent(uint32_t n);                    // they were asked to pass something on, and nothing was heard
  size_t callNear(uint8_t* o, uint32_t n);
  struct Out { uint32_t next = 0; bool mesh = false, carried = false; bool called = false; bool used = false; Type type; uint32_t to; uint16_t seq; uint8_t tries; uint32_t at; };
  static constexpr int OUT = 24;
  Hal& hal; Out out[OUT]; uint16_t seq = 1;
  uint32_t seenFrom[32] = {0}; uint16_t seenSeq[32] = {0}; uint8_t seenN = 0;
  uint32_t ackTo[8]; uint16_t ackSeq[8]; uint8_t ackMode[8]; uint32_t ackVia[8]; int nAck = 0; uint8_t broadcasts = 0;
  uint32_t helloAt = 0, posAtMs = 0, posGap = 9000; Fix lastSent; bool dirty = false; uint32_t dirtyAt = 0;
  uint8_t clipOut[MAX_CLIP], clipIn[MAX_CLIP]; size_t clipN = 0, inN = 0; uint16_t clipId = 0, inId = 0; uint32_t left = 0, round = 0, inGot = 0, inFrom = 0, clipAt = 0, fastUntil = 0, gotFor = 0; uint16_t gotId = 0; uint32_t gotMap = 0;
  uint8_t enterFast = 0, callTries = 0, rounds = 0, inParts = 0; bool fastOn = false,  inDone = false; uint32_t quietAt = 0;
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
