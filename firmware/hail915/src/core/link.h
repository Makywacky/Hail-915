// Channel hopping. Everyone listens on the same channel, and that channel changes every second.
// Long packets also hop while they are being sent, so no channel is used for more than 0.4 s in 20 s.
// Shared time comes from GPS when there is a fix, otherwise from the other messengers.
// Three modes. LONG (SF12, 125 kHz): texts, furthest reach. FAR (SF11, 250 kHz): positions, hellos and nearby friends, four times quicker.
// FAST (SF9): voice. Everyone listens LONG in every third second and FAR in the others. During voice, four of every five seconds are FAST.
// CLEAR (SF7, 500 kHz): live speech with good sound, for friends nearby. In a FAST second it sends up to six short packets, each on a channel of its own.
// LONG only fits the 0.4 s limit because its warm-up is cut to the shortest the chip allows: the chip can first hop after the first header
// symbol, so the opening is 6 + 4.25 + 1 symbols = 0.37 s (SX1276 data sheet, RegHopPeriod).
// Standby: a sleeping unit listens for a moment every 0.3 s on one channel it told its friends about. To wake it, a caller sends
// one 0.385 s burst of plain chirps there, then a call packet on channels that follow from it. That needs no shared clock.
// Texts in LONG go out twice, one right after the other, on other channels, without waiting for an answer in between. Damaged copies are kept and
// put together. The second copy holds different, calculated bytes: whatever comes in whole from any of the copies helps, see parity.h. A try after that
// sends more of those. Texts of over 116 letters send one part each time. A checksum decides if the result is right, so a wrong one is never shown.
// Repairs, for all other packets: when one arrives damaged, the receiver sends back one byte of fingerprint for every small chunk it got. The sender compares
// them with what it sent and sends only the wrong chunks. Nothing is added to the first try.
// Portable C++: the same code runs on the ESP32-S3 and in the tests.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace hop {

constexpr int CHANNELS = 50, SLOT_MS = 1000;
enum Speed : uint8_t { FAR = 0, FAST = 1, LONG = 2, CLEAR = 3 };
constexpr int SF[4] = {11, 9, 12, 7}, BW_KHZ[4] = {250, 250, 125, 500}, PREAMBLE[4] = {8, 8, 6, 8}, HOP_SYMBOLS[4] = {46, 96, 10, 1000};   // pieces of 0.38, 0.2 and 0.33 s: as few as the 0.4 s limit allows, because a packet is lost if any of its pieces is
constexpr double SYMBOL_MS[4] = {8.192, 2.048, 32.768, 0.256};
constexpr int BURST_MS = 385, SNIFF_EVERY_MS = 300, CALL_GAP_MS = 100, CALL_WAIT_MS = 1100, SPARE_EVERY = 3;   // a burst always covers one whole sniff (2 symbols = 66 ms)
constexpr int callChannel(int wake, int k) { return (wake + 25 + 7 * k) % CHANNELS; }          // where the call goes after a burst on channel wake
constexpr int LONG_EVERY = 3, SHARED = 5;                                              // every fifth second is FAR for everyone
constexpr int TURNS = 6, TURN_MS = 150, TURN_START = 35;                  // CLEAR: six turns in a second
constexpr int STAMP = 6;                                               // time and rank in front of every packet
constexpr int DWELL_MS = 400, DWELL_WINDOW_MS = 20000;
constexpr uint32_t FIRST_KHZ = 902750, STEP_KHZ = 500;                  // 902.75 to 927.25 MHz
constexpr uint32_t khz(int ch) { return FIRST_KHZ + STEP_KHZ * ch; }

int symbols(size_t bytes, Speed sp);           // after the preamble
uint32_t airMs(size_t bytes, Speed sp = FAR);

struct Phy {                                   // what the link needs from the radio chip
  virtual void listen(int channel, Speed sp) = 0;
  virtual void send(int channel, Speed sp, const uint8_t* p, size_t n) = 0;       // at once
  virtual void burst(int channel) = 0;         // plain LONG chirps until endBurst
  virtual void endBurst() = 0;
  virtual int hearing() = 0;                   // 0 nothing, 1 maybe a signal, 2 a packet is coming in
  virtual uint32_t rnd() = 0;
  virtual ~Phy() {}
};

class Link {
 public:
  explicit Link(Phy& p, uint32_t networkKey = 0x4861696C) : phy(p), key(networkKey) {}
  void begin(uint32_t ms);
  void tick(uint32_t ms);                      // every few milliseconds
  void gpsTime(uint32_t ms, uint64_t utcMs);   // UTC at that moment, only with a fix
  bool wantsPacket() const { return (!outN || held) && !callStage; }
  bool wantsReply() const { return !repN && callStage < 2; }
  bool offerReply(const uint8_t* p, size_t n, Speed sp);       // answers go before anything else that is waiting
  bool offer(const uint8_t* p, size_t n, Speed sp = FAR, bool answer = true, bool twice = false);   // false: the last one is still waiting
  bool wakeCall(int wakeChannel, const uint8_t* p, size_t n);   // burst, then this packet
  size_t receivedCall(uint32_t ms, uint8_t* p, size_t n);       // a call that woke us: take over the caller's time
  static uint32_t stamped(const uint8_t* p) { uint64_t t = 0; for (int i = 4; i >= 0; i--) t = t << 8 | p[i]; return (uint32_t)(t / 100); }      // the sender's time in a packet as it came in, in seconds
  void dropCall() { if (callStage == 1) callStage = 0; }        // not needed any more
  void slept(uint32_t ms);                     // after standby: our time is only a guess again
  void resume(uint32_t ms, int64_t net, uint32_t offMs);        // after being switched off for offMs: the shared time, as our own slow clock kept it
  bool busy() const { return sending || callStage || outN || repN || fixN || hurtN; }
  Speed airSpeed() const { return baseSp; }
  int hopChannel(int k) { return pieceChannel(baseSlot, k, baseSp); }   // where the packet in the air goes for its k-th piece
  void sent(uint32_t ms);
  size_t received(uint32_t ms, uint8_t* p, size_t n);      // at the end of a packet. Moves the contents to the front, returns their length
  void listenNowPublic() { listenNow(); }
  bool mine(uint32_t n) const; size_t damaged(uint32_t ms, uint8_t* p, size_t n);       // a packet that arrived with errors. Returns a length if it could be used after all
  uint32_t me[4] = {0};                        // our number and labels, to know which damaged packets are for us
  uint8_t ackTag[2]; bool ackSealed = false;   // how the answer to the packet that is offered next will end
  uint32_t reports = 0, fixes = 0, rebuilt = 0, guessedAnswers = 0, joined = 0;      // fixes goes up when a friend is repairing our last packet: no need to send it again yet
  void broken(uint32_t ms) { clock(ms); listenNow(); }     // a damaged packet: back to the current channel
  void voice(bool on, bool shared) { fast = on; sharedOnly = on || shared; }   // shared: the other one may already be FAST, so send FAR packets only in the shared seconds
  // Live speech. When wantsBurst says so, hand over everything that goes out in the coming FAST second.
  bool wantsBurst(); void addBurst(const uint8_t* p, size_t n, Speed sp);
  void dropReply() { if (repN && !asideN && repSp != FAST && (repSp != LONG || repAgain) && (rep[STAMP + 2] & 15) == 7) { memcpy(aside, rep, repN); asideN = repN; asideSp = repSp; } repN = 0; repAgain = false; }        // something more urgent has to be said first, a tick for a text after it
  void earClear(bool on) { if (on != clearEar) { clearEar = on; earFrom = net() / SLOT_MS + 1; } }      // from the next second on: listen for CLEAR packets in the FAST seconds
  bool torn = false;                           // the packet damaged() just returned still has wrong bytes in it (live speech)
  uint32_t burstsLost = 0, burstsLate = 0; bool clearOut = false;   // clearOut: the next burst will be CLEAR
  uint8_t home = 255, friendAt[6] = {0}, dozing[2] = {0}; int friendsN = 0, dozingN = 0;      // our own meeting channel and those of our friends
  void search() { searchUntil = now + 180000; }            // look for others with a different rhythm

  Speed heardAs = FAR;                         // mode of the last packet received
  bool sending = false; uint32_t calls = 0, packets = 0, probes = 0, deferred = 0, merges = 0, meets = 0;      // meets: heard someone with another rhythm
  int rank() const;                            // 0 GPS now, 1-199 minutes since GPS time, 200+ no GPS time
  uint64_t net() const { return now + offset; }
  int channel(uint64_t slot, int k);
 private:
  Phy& phy; uint32_t key, last32 = 0; uint64_t now = 0; int64_t offset = 0;
  bool gps = false; uint64_t syncAt = 0; uint8_t syncRank = 200;
  // Meeting without a shared time: whoever hears nobody calls on a channel of their own, that their friends know, as often as the airtime limit lets them: every 21 s.
  // Whoever is lost listens there, one friend after the other, in turn with calling around.
  static constexpr uint64_t FIXED = 1ull << 60; uint64_t homeAt = 0, answersTill = 0, unsureTill = 0, lostFrom = 0;      // (after such a call the answers come in our own rhythm; having met someone, we go on calling there until they have been heard)
  int waitingAt() const { if (!friendsN || fast || !lost() || rank() < 200 || callStage > 1 || now < answersTill || (doubt && doubt < 9000 && now - syncAt < 26000)) return -1; uint64_t w = now - lostFrom; return w % 32000 > 25000 ? -1 : friendAt[w / 32000 % friendsN]; }
  uint32_t doubt = 0; uint64_t tuned = ~0ull, baseSlot = 0, holdSince = 0, heardAt = 0, searchUntil = 0, seekUntil = 0, probeAt = 0, waitUntil = 0, replyAt = 0, sentAt = 0; uint32_t sendMs = 0; int silent = 0;
  struct Burst { uint8_t d[256]; size_t n; } burst_[TURNS]; int burstN = 0, burstI = 0; Speed burstSp = FAST; uint64_t burstSlot = 0, lastBurst = 0; bool clearEar = false; uint64_t earFrom = 0; int turn = 0, tunedTurn = 0;
  static int turnAt(int phase) { return phase / TURN_MS < TURNS ? phase / TURN_MS : TURNS - 1; }
  uint64_t clearBlock = ~0ull; uint8_t clearPerm[CHANNELS]; int walkChannel(uint64_t slot, int k, int step); bool sendBurst(uint64_t slot, int phase);
  int replies = 0; int64_t replyOff = 0;
  bool leaving = false; int64_t newOffset = 0; uint8_t newRank = 0; uint64_t leaveBy = 0;
  uint8_t outAck[3] = {0}, lastAck[3] = {0}, rep[48], aside[48]; size_t asideN = 0; Speed asideSp = FAR; size_t repN = 0; Speed repSp = FAR; uint64_t longUntil = 0, answerUntil = 0; uint64_t outSince = 0; bool held = false, outAnswer = true, wantAnswer = false;   // after a LONG packet we keep listening LONG a moment (longUntil), and the answer may start at once (answerUntil)
  bool mayStart(Speed sp, uint64_t slot, int phase, bool reply = false); uint64_t quickUntil = 0, tellFrom = 0;
  uint8_t out[256]; size_t outN = 0; Speed outSp = FAR, baseSp = FAR; bool fast = false, sharedOnly = false;
  int startAt = 150; uint64_t startSlot = ~0ull;   // a fresh random starting moment every second, so two units rarely begin together
  int callStage = 0, callCh = 0; struct Called { int ch = -1; uint64_t at = 0; } called[6]; int calledN = 0; bool calling = false; uint64_t callAt = 0, expectUntil = 0; uint8_t callP[64]; size_t callN = 0;
  uint64_t longBlock = ~0ull; uint8_t longPerm[CHANNELS]; bool repAgain = false; uint64_t heldRep = 0;     // a LONG answer goes out a second time in the next LONG second
  int longChannel(uint64_t slot, int k);
  bool inTheWay(uint64_t slot, size_t n, Speed sp), touches(uint64_t slot, size_t n, Speed sp);
  int pieceChannel(uint64_t slot, int k, Speed sp) { return slot >= FIXED ? (slot - FIXED + 7 * k) % CHANNELS : calling ? callChannel(callCh, k) : sp == LONG ? longChannel(slot, k) : sp == CLEAR ? walkChannel(slot, turn + k, TURNS) : sp == FAST ? walkChannel(slot, k, 5) : channel(slot, k); }
  Speed plan(uint64_t slot) const { return fast && slot % SHARED ? FAST : fast || slot % LONG_EVERY ? FAR : LONG; }
  bool lost() const { return !heardAt || now - heardAt > 1800000; }      // half an hour without company: the clocks may have drifted apart
  bool alone() const { return !heardAt || now - heardAt > 60000; }
  Speed speedAt(uint64_t slot) const { if (!fast && now < longUntil) return LONG; return lost() && rank() >= 200 && now >= expectUntil && !fast ? FAR : (slot >= earFrom ? clearEar : !clearEar) && plan(slot) == FAST ? CLEAR : plan(slot); }   // lost units only listen for the quick search calls
  struct Use { uint64_t at = 0; uint16_t ms = 0; uint8_t ch = 0; }; Use used[96]; int usedN = 0;
  uint64_t permBlock = ~0ull; uint8_t perm[CHANNELS];
  void clock(uint32_t ms); void listenNow(); bool allowed(uint64_t slot, size_t n, Speed sp = FAR); void transmit(uint64_t slot, Speed sp, const uint8_t* p, size_t n, int which = -1);
  static constexpr uint8_t REPORT = 'D', REPAIR = 'R';
  static size_t chunkOf(Speed sp) { return sp == LONG ? 5 : 10; }
  struct Last { uint8_t d[256]; size_t n = 0; Speed sp = FAR; uint8_t id = 0; uint64_t at = 0; } last;      // what we sent last, and may have to repair
  uint8_t hurt[256]; size_t hurtN = 0; Speed hurtSp = FAR; uint8_t hurtId = 0, hurtTries = 0; uint64_t hurtAt = 0, askAt = 0;   // a damaged packet that is being repaired
  uint8_t fix[256]; size_t fixN = 0; Speed fixSp = FAR; bool fixAnswer = false;                             // the report or repair waiting to go out
  void report(); bool answerReport(const uint8_t* p, size_t n); size_t mend(uint8_t* p, size_t n, bool whole); size_t control(uint8_t* p, size_t n, bool whole);
  static constexpr int COPIES = 6; static constexpr size_t MAX_TEXT_PACKET = 220, MAX_TWICE = 130;
  // First byte of a text that is sent in parts: highest bit, which part (0 the text itself, 1 to 3 calculated from it), 5 bits that mark the text
  static int partIn(const uint8_t* p, size_t n) { return n > STAMP && p[STAMP] & 0x80 ? p[STAMP] >> 5 & 3 : -1; }
  int part = 0, textMark = 0; struct Begun { uint32_t sum = 0; uint64_t at = 0; int next = 0; } begun[4]; void carryOn(uint32_t sum);
  int copy = 0; uint64_t copyFrom = 0;           // sending: 1 = the first copy is next, 2 = the second one, 3 = one part a round (long texts)
  struct Kept { uint8_t d[MAX_TEXT_PACKET + 4]; size_t n = 0; uint64_t at = 0; int id = 0; } kept[COPIES];      // damaged copies of texts. id: below 0 when only the last half byte tells
  bool keeps(size_t n) const { for (const Kept& k : kept) if (k.n && k.n + 4 + STAMP == n && now - k.at < 90000) return true; return false; }
  uint16_t answerSeen = 0; uint8_t lastId[10] = {0};      // which bytes of the answer we wait for have been seen
  struct Done { uint8_t d[MAX_TEXT_PACKET + 4]; size_t n = 0; uint64_t at = 0; } done; void got(const uint8_t* p, size_t l);      // the last text that came in whole or was put together
  uint32_t doneSum = 0; uint64_t doneUntil = 0;  // this text is already in: its second copy needs no second answer
  size_t join(uint8_t* p, size_t n); size_t whole(uint8_t* p, size_t n); void awaitSecond(size_t n); uint64_t nextLong() const;
  bool call(); void adopt(int64_t off, uint8_t r); static int64_t dist(int64_t a) { return a < 0 ? -a : a; }
};
}  // namespace hop
