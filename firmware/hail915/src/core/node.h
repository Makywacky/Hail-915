// Messenger protocol: radio numbers, friends, texts, live positions. What goes between friends is encrypted, see seal.cpp.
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
constexpr uint32_t LABEL_SECONDS = 900;       // how long a label stays the same
constexpr size_t TAG = 6, POS_LEN = 11;      // check value at the end of what is sealed; what a position consists of
enum : uint8_t { OPEN = 5, SEALED = 6, PLAIN = 7 };      // the version on the air: readable by all, or sealed. PLAIN never leaves the Hail
enum Clip : uint8_t { NO_CLIP, CALLING, SENDING_FAST, SENDING_FAR, ARRIVED, FAILED };

struct Hal {                                  // what the protocol needs from the machine it runs on
  virtual uint32_t ms() = 0;                  // milliseconds since start
  virtual uint32_t rnd() = 0;
  virtual uint32_t epoch() { return 0; }      // seconds since 1970 from GPS, 0 when unknown
  virtual uint32_t radioTime() { uint32_t e = epoch(); return e ? e : ms() / 1000; }      // seconds, the same for all Hails that hear each other
  virtual void save(const void*, size_t) {}
  virtual size_t load(void*, size_t) { return 0; }
  virtual void clip(uint32_t from, const uint8_t*, size_t) {}   // a voice clip arrived, still compressed. It is also a message, with number from and seq lastClip
  virtual void hear(uint32_t from) {}         // a friend starts to talk
  virtual void sound(Quality, uint16_t at, const uint8_t*) {}      // one frame of it, at in units of 20 ms
  virtual void hearEnd() {}
  virtual void tried(bool far, bool ok, int rssi) {}            // one packet of the range test: which mode, whether the answer came, and how strong it was
  virtual ~Hal() {}
};

enum Type : uint8_t { TALK = 0, HELLO = 1, WHO, REQUEST, ACCEPT, REMOVE, TEXT, ACK, POSITION, STOP, VOICE_ON, VOICE, VOICE_GOT, WAKE, SLEEPING, MESH, KEY };      // KEY goes out as HELLO, but sealed
enum Mode : uint8_t { M_FAR = 0, M_FAST = 1, M_LONG = 2, M_CALL = 3 };   // same order as the radio's modes; M_CALL = wake burst, then this packet
enum Friend : uint8_t { NONE, ASKED, ASKS_ME, FRIENDS };
enum Sent : uint8_t { INCOMING, WAITING, DELIVERED };

struct Fix { int32_t lat = 0, lon = 0; uint8_t kmh = 0, battery = 0; bool ok = false; };  // degrees * 1e7

struct Keys {                                 // of one friendship
  bool made = false, printed = false, ready = false, tagged = false, knowsMe = false, checked = false, again = false;    // printed: we have their fingerprint. again: they ask as if they were new
  uint8_t root[32] = {0}, pub[32] = {0}, print[16] = {0}, tag[16] = {0};      // root: our private half until ready, then the shared secret. tag: what their labels are made of
  uint32_t code = 0;                          // six digits, the same on both sides
};
struct Labels { bool ok = false; uint32_t per = 0, v[3] = {0}; void update(const uint8_t* tag, uint32_t period); };     // for the last, this and the next quarter hour
struct Contact {
  Keys k;                                     // a friend is who has these keys
  uint32_t number = 0, real = 0;              // number: what this Hail files them under. real: the number they have. Different only for a second friend with the same number
  uint16_t device = 0;                        // which physical messenger last used this number
  char name[NAME_LEN + 1] = {0};              // what you call them
  bool renamed = false;                       // you chose the name, so theirs does not replace it
  Friend state = NONE;
  uint8_t unread = 0;
  // the rest starts fresh after a restart
  Fix pos; uint32_t posAt = 0, heardAt = 0, quickAt = 0; int16_t rssi = 0; bool heard = false, live = false;
  uint8_t wakeCh = 255, calls = 0; bool asleep = false, calling = false;   // the channel they said they can be woken on
  uint8_t hops = 0; uint32_t meshAt = 0;      // how many others passed on what we last got from them, and when that was
  uint32_t lastSeen() const { return !heard ? meshAt : meshAt && (int32_t)(meshAt - heardAt) > 0 ? meshAt : heardAt; }     // 0 = never
  Labels labels; uint32_t came = 0; uint8_t posKey[16] = {0}, posKeyId = 0, posKeySeen = 0; bool hasMine = false; uint32_t posCtr = 0, talkCtr = 0, callCtr = 0, wakeCtr = 0;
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
  void flush() { if (dirty) store(); }        // before the power goes: save now instead of in a moment

  // radio side
  void met();                                 // someone with another rhythm turned up, perhaps the one we are waiting for: soon try again what is waiting
  bool maybeUp(const Contact* c) { return c && c->heard && !c->asleep && t() - c->heardAt < 1800000; }       // quiet, but they did not say good night: one quick try before a wake-up call, which takes long
  bool dropCall = false;                      // the friend we are about to wake has just been heard: no need to call
  int dozing(uint8_t* ch, int max) {       // where the friends who sleep now can be called, the ones heard last first. + 128: only silent, perhaps asleep
    const Contact* got[4]; int k = 0; if (max > 4) max = 4;
    while (k < max) {
      const Contact* b = nullptr; uint32_t least = 3600000;
      for (int i = 0; i < nContacts; i++) { const Contact& c = contacts[i]; uint32_t quiet = c.heard ? t() - c.heardAt : 3000000; bool taken = false; for (int j = 0; j < k; j++) taken |= got[j] == &c; if (!taken && c.state == FRIENDS && (c.asleep || quiet > 170000) && quiet < least && wakeOf(&c) < WAKE_CHANNELS) b = &c, least = quiet; }
      if (!b) break; got[k] = b; ch[k++] = wakeOf(b) | (b->asleep ? 0 : 128);
    }
    return k;
  }
  int homes(uint8_t* ch, int max) { int k = 0; for (int w = 1; w >= 0; w--) for (int i = 0; i < nContacts && k < max; i++) { bool waits = false; for (Out& o : out) waits |= o.used && o.to == contacts[i].number; if (contacts[i].state == FRIENDS && waits == w) ch[k++] = homeChannel(contacts[i].real); } return k; }      // the meeting channels of friends, first of those we have something for
  void beingRepaired();                       // a friend has most of our last packet and is fetching the rest: do not send it again yet
  size_t nextReply(uint8_t* out);             // answers. Ask for these first
  size_t nextPacket(uint8_t* out);            // 0 = nothing to send. Call only when the channel is quiet
  void received(const uint8_t* p, size_t n, int rssi, uint8_t mode = M_FAR);

  static constexpr int MAX_TWICE = 130, MAX_CODED = 220;        // longer texts (over 116 letters) go out once a round: two copies would need too many channels. The same as in link.h
  static constexpr size_t SEAL = TAG; bool answer = false; bool twice = false;                        // the packet nextPacket just made is for one person, who will answer
  uint8_t mode = M_FAR, callCh = 0;           // how to send the packet nextPacket just made, and for M_CALL on which wake channel
  bool voiceMode();                           // true: use the fast mode now
  bool voiceShared() const { return (clipState == CALLING || talking == REACHING) && rang > 1; }

  // standby
  uint8_t wakeCh = 0; uint32_t wakeDay = 0;   // where we can be woken. Told in every packet, new every day
  static uint8_t homeChannel(uint32_t number) { return (number * 2654435761u >> 8) % WAKE_CHANNELS; }   // spare one, for friends who missed the last one
  void newWakeChannel(); static int wakeChannel(const uint8_t* tag, uint32_t real, uint32_t day); int wakeOf(const Contact* c);
  void used() { usedAt = t(); saidNight = false; }
  uint32_t lastUse() const { return usedAt; }
  bool restful(uint32_t after);               // unused for this long, and nothing going on
  bool readyToSleep(uint32_t after = STANDBY_AFTER);   // says good night first, then true
  uint32_t sleepFor();                        // ms until something has to be tried again
  void wokeUp(bool byPerson);
  bool wakesMe(const uint8_t* p, size_t n, uint32_t sentAt = 0);   // is this call for us, from someone we know? sentAt: the caller's time. In a long standby our own clock drifts too far to know today's labels

  // user side
  bool ready() const { return name[0] != 0; }
  void setName(const char* s);
  void newNumber();                           // a random one
  bool pickNumber(uint32_t n);                // your own choice, only before there are friends. For 3 minutes it asks around whether somebody has it already: numberClash
  bool checking() const { return askLeft > 0; } bool picked = false; static bool goodNumber(uint32_t n) { return n >= 1000000 && n <= NUMBER_MAX; }
  static void befriend_(Node& a, Node& b); uint32_t t_() { return t(); }       // for the tests
  void checked(uint32_t n) { Contact* c = find(n); if (c && c->k.ready) { c->k.checked = !c->k.checked; touch(); } }     // the user compared the codes, or takes it back
  void stir(const void* p, size_t n);         // adds chance from outside to the random numbers
  void names(uint32_t o[4]);                  // what we may be called in a packet for us
  uint8_t answerTag[2]; bool answerSealed = false;      // what the answer to the packet nextPacket just made will end with
  Contact* add(uint32_t number, const char* called = nullptr);   // makes the contact and asks them
  bool accept(uint32_t number);
  void remove(uint32_t number);               // also declines a request
  void rename(uint32_t number, const char* called);
  bool sendText(uint32_t number, const char* text);
  void forget(int i);                         // delete a message on this Hail. One that still waits is not sent any more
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
  // Range test: a small packet to one friend every few seconds, in FAR and LONG by turns, and what comes back. Walk away and see how far it goes
  struct Trial { uint32_t who = 0, at = 0, startAt = 0; uint16_t seq = 0, sent[2] = {0}, got[2] = {0}; bool wait = false, longer = false, last = false; uint8_t row = 0; int16_t rssi = 0; bool find = false, soft = false, softly = false; uint16_t n = 0; } trial;      // [0] FAR, [1] LONG. row: how many were lost one after the other
  struct Dot { int32_t lat, lon; uint8_t far, lng; } dots[150]; int nDots = 0;                    // where it worked. 0 not tried there, 1 lost, 2 arrived
  // The same to find a friend: more often, and only how strong the answer is counts (find, n: how many came). soft: they are asked to answer with little power. softly: they were, for the last answer
  uint32_t soughtBy = 0, soughtTill = 0, softTill = 0; bool sought() { return soughtBy && (int32_t)(soughtTill - t()) > 0; } bool soft() { return softTill && (int32_t)(softTill - t()) > 0; }      // the other side: who is looking for us
  bool trialStart(uint32_t number, bool find = false); void trialStop(); void trialDone(bool ok, int rssi);
  Contact* find(uint32_t number);             // by what they are filed under
  Contact* findReal(uint32_t n) { Contact* best = nullptr; for (int i = 0; i < nContacts; i++) if (contacts[i].real == n && (!best || contacts[i].state > best->state)) best = &contacts[i]; return best; }      // by the number they have
  bool twin(const Contact& c) const { for (int i = 0; i < nContacts; i++) if (&contacts[i] != &c && contacts[i].real == c.real) return true; return false; }
  void markRead(uint32_t number);

  char name[NAME_LEN + 1] = {0};
  uint32_t number = 0; uint16_t device = 0;
  bool visible = true, numberClash = false; void setVisible(bool v) { visible = v; touch(); }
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
  uint8_t askLeft = 0; uint32_t askNext = 0; bool sayMine = false;      // asking who has our number; somebody asked for ours
  Outgoing said; bool pressed = false, saidEnd = false, keepable = true, wantClear = false; uint8_t talkId = 0; uint32_t talkSeq = 0; uint32_t wantAt = 0, reportAt = 0, talkAt = 0, wantFrom = 0; uint8_t nextHow = 1; uint32_t endSentAt = 0; int endsLeft = 0, liveFrames = 0, burstK = -1, burstPackets = 0, burstFrames = 0; uint8_t parity[CLEAR_FRAMES * 45];
  uint32_t tellClearAt = 0; bool ended = false, hurry = false, ear = false, gotEnd = false; uint8_t hearId = 0, lastHearId = 0; uint32_t heardTalk = 0, flipAt = 0, toldAt = 0, lastHearFrom = 0, lastHearAt = 0, noClearUntil = 0, expectAt = 0; uint16_t endAt = 0; uint32_t gotUnits = 0, hadUnits = 0; uint16_t hadAt = 0; int16_t talkRssi = -128; int tellAgain = 0; uint32_t tellTo = 0, tellAt = 0; uint8_t tellId = 0, tellPct = 0, tellWant = 0;
  uint8_t part[CLEAR_PACKETS + 1][CLEAR_FRAMES * 45]; uint8_t partHave = 0; uint16_t partAt = 0; uint8_t partTotal = 0;
  void talkLoop(uint32_t now); void talkIn(const uint8_t* p, size_t n, int rssi, bool torn); void talkGot(const uint8_t* b); void hearFrames(Quality q, uint16_t at, const uint8_t* d, int k); void hearStop(uint32_t now); void toClip(); uint32_t wakeAt_ = 0, talkWait = 0, lastTalkTo = 0; bool callFirst(const Contact* c, uint32_t now);
  bool near(const Contact* c); uint8_t pick(const Contact* c, int tries);
  uint32_t clipWait = 0; bool clipWent = false;
  int lastTry = -1; int lastOut = -1; uint32_t lastWait = 0;     // the try that was handed over last. Its waiting time starts when it has left
  uint32_t usedAt = 0, strangerAt = 0, strangers = 0; bool saidNight = false;
  // mesh
  struct Near { uint32_t number = 0, real = 0, at = 0; int16_t rssi = 0; uint8_t wakeCh = 255, calls = 0, missed = 0; bool asleep = false; } nears[24];        // heard directly
  struct Path { uint32_t dest = 0, via = 0, at = 0; uint8_t hops = 0; } paths[24];                                                    // heard through someone
  struct Seen { uint32_t from = 0, to = 0, at = 0, passedAt = 0; uint16_t seq = 0; uint8_t type = 0; bool done = false, sealed = false; uint16_t dev = 0; } seenM[32]; uint8_t seenMN = 0;
  struct Pass { uint32_t callAt = 0; uint8_t calls = 0; bool used = false, called = false; Type type; uint32_t from, to, before, next, at; uint16_t dev, seq; uint8_t hops, tries, others, how, n; bool sealed; uint32_t wTo, wFrom; uint8_t d[TEXT_LEN + SEAL]; } pass[8];
  struct Back { uint32_t to, from, next; uint16_t seq; uint8_t hops, how; bool sealed; uint16_t dev; uint32_t wTo, wFrom; } back[8]; int nBack = 0;                                    // answers on their way back
  uint32_t viaNow = 0; uint8_t hopsNow = 0; uint32_t meshPosAt = 0; uint8_t meshPos = 0, turn = 0; int lastPass = -1;
  Near* nearOf(uint32_t n) { for (Near& x : nears) if (x.number && (x.number == n || x.real == n)) return &x; return nullptr; }      // strangers go by their label, and by their number too if they show themselves
  void heardFrom(uint32_t n, int rssi, uint8_t ch, bool night, uint32_t real = 0); void learn(uint32_t dest, uint32_t via, uint8_t hops); void nameNears();
  bool direct(uint32_t n, uint32_t within) { Near* x = nearOf(n); return x && t() - x->at < within; }
  bool company(uint32_t except, uint32_t within); uint32_t nextHop(uint32_t dest, uint32_t not1, uint32_t not2, int tries, bool& known);
  Seen* seenId(uint32_t from, uint32_t to, uint16_t s, uint8_t ty, bool make);
  size_t meshHead(uint8_t* o, Type ty, uint8_t hops, uint32_t to, uint16_t s, uint32_t next);
  void meshIn(const uint8_t* p, size_t n, int rssi, uint8_t how); void arrivedAt(uint32_t from, uint32_t to, uint16_t s, uint16_t dev, bool sealed); void sendBack(Back b);
  size_t rawMesh(uint8_t* o, bool sealed, Type ty, uint8_t hops, uint32_t wTo, uint32_t wFrom, uint16_t dev, uint16_t s, uint32_t next);
  size_t passPacket(uint8_t* o, Pass& x, uint32_t now); uint8_t modeTo(uint32_t n, int tries); bool mustCall(uint32_t n);
  bool ghost(const Near* x) { return x->number > NUMBER_MAX && !x->asleep && t() - x->at > 170000; }      // no sign and no good night: left, or they go by another label now
  template <class X> void unanswered(X& x, uint32_t not1, uint32_t not2); void silent(uint32_t n);                    // they were asked to pass something on, and nothing was heard
  size_t callNear(uint8_t* o, uint32_t n);
  struct Out { uint32_t next = 0; uint32_t callAt = 0; uint8_t calls = 0; bool mesh = false, carried = false; bool called = false, close = false; bool used = false; Type type; uint32_t to; uint16_t seq; uint8_t tries; uint32_t at; uint32_t wTo = 0, wFrom = 0, per = 0; };       // wTo, wFrom: the labels it went out with, kept for as long as they are good
  static constexpr int OUT = 24;
  Hal& hal; Out out[OUT]; uint32_t metAt = 0;
  // Every packet we make has its own number, never used twice, also not after a restart: seqLimit is saved ahead of time
  uint32_t seq = 1, seqLimit = 0; uint16_t next() { if (!(uint16_t)seq) seq++; if ((int32_t)(seqLimit - seq) < 512) { seqLimit = seq + 4096; touch(); } return seq++; } uint32_t full(uint16_t s) const { return seq - (uint16_t)(seq - s); }
  // encryption and labels, see seal.cpp
  uint8_t pool[32] = {0}, tag[16] = {0}, posKey[16] = {0}, posKeyId = 0; Labels mine; uint32_t nightLabel[3] = {0}; bool replySealed = false; uint16_t replyDev = 0; uint32_t replyTo = 0, replyFrom = 0; Out* wiring = nullptr;
  struct Gone { uint32_t number = 0, real = 0; Keys k; } gone[6]; uint8_t goneN = 0;      // removed a moment ago: still needed to tell them
  void random(uint8_t* o, size_t n); Keys* keysOf(uint32_t n, bool removed = false); void newKeys(Contact& c); static void print(uint8_t* o16, const uint8_t* pub); bool agree(Contact& c, const uint8_t* pub); void newPosKey();
  uint32_t atTime = 0; uint32_t period(); uint32_t label(); uint32_t farLabel(uint32_t n); uint32_t toWire(uint32_t n, bool removed = false); uint32_t fromWire(uint32_t v); uint32_t meFor(uint32_t to, bool removed = false);
  size_t wire(uint8_t* o, size_t n); bool unseal(Type ty, uint32_t from, uint32_t ctr, const uint8_t* b, size_t& l, uint8_t* out); void wrap(uint8_t* o16, const uint8_t* key, uint32_t from, uint32_t to, uint32_t ctr); void sealTag(uint8_t* o, Contact& c); bool openTag(const uint8_t* b, Contact& c); bool openPosition(const uint8_t* key, uint32_t from, uint32_t ctr, const uint8_t* b, size_t l, uint8_t* out);
  size_t sealSpeech(uint8_t* p, size_t n, uint32_t to); size_t openSpeech(uint8_t* p, size_t n, uint32_t from, uint32_t& good);
  static bool newer(uint32_t& last, uint32_t v) { if (last && (int32_t)(v - last) < 0) return false; last = v; return true; }      // false: a recording of an old packet
  uint32_t realOf(uint32_t n); uint32_t whichOne(uint32_t real, Type ty, const uint8_t* b, size_t l); template <class F> uint32_t opener(uint32_t real, F f) { for (int i = 0; i < nContacts; i++) if (contacts[i].real == real && f(contacts[i].number)) return contacts[i].number; return 0; }
  size_t makeReply(uint8_t* o); size_t makePacket(uint8_t* o); size_t contents(uint8_t* o, size_t n, Out& x);
  bool canSend(const Out& x); size_t whereAmI(uint8_t* o, size_t n, uint16_t s); int wrapFast = 0; uint32_t shareAt = 0; uint8_t wrapNext = 0, wrapTurn = 0;
  uint32_t seenFrom[128] = {0}, seenSeq[128] = {0}; uint8_t seenN = 0;
  struct Ack { uint32_t to, via; uint16_t seq, dev; uint8_t mode; bool sealed; uint32_t wTo, wFrom; bool voice; } ack[8]; int nAck = 0; uint8_t broadcasts = 0;
  uint32_t helloAt = 0, helloLast = 0, posAtMs = 0, posGap = 9000; Fix lastSent; bool dirty = false; uint32_t dirtyAt = 0;
  uint8_t clipOut[MAX_CLIP], clipIn[MAX_CLIP]; size_t clipN = 0, inN = 0; uint16_t clipId = 0, inId = 0; uint32_t left = 0, round = 0, inGot = 0, inFrom = 0, clipAt = 0, fastUntil = 0, gotFor = 0; uint16_t gotId = 0; uint32_t gotMap = 0;
  uint8_t enterFast = 0, callTries = 0, rang = 0, rounds = 0, inParts = 0; bool fastOn = false,  inDone = false; uint32_t quietAt = 0;
  size_t clipPacket(uint8_t* o, uint32_t now); uint32_t noFastTo = 0, noFastUntil = 0; bool gotAny = false;
  void startRound() { round = 0; uint32_t l = left; for (int i = 0; i < 8 && l; i++) { round |= l & (0 - l); l &= l - 1; } }   // up to 8 parts, then wait for the list
  uint32_t t();
  void queue(Type ty, uint32_t to, uint16_t s = 0);
  void drop(Type ty, uint32_t to);
  bool duplicate(uint32_t from, uint32_t s);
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
