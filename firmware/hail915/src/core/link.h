// Channel hopping. Everyone listens on the same channel, and that channel changes every second.
// Long packets also hop while they are being sent, so no channel is used for more than 0.4 s in 20 s.
// Shared time comes from GPS when there is a fix, otherwise from the other messengers.
// Two speeds: FAR (SF11, longest range) for everything, FAST (SF9) while two messengers exchange voice.
// During voice every fifth second stays FAR, so texts and positions still get through.
// Portable C++: the same code runs on the ESP32-S3 and in the tests.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace hop {

constexpr int CHANNELS = 50, SLOT_MS = 1000;
enum Speed : uint8_t { FAR = 0, FAST = 1 };
constexpr int SF[2] = {11, 9}, HOP_SYMBOLS[2] = {24, 96}, BW_KHZ = 250, PREAMBLE = 8;   // a piece lasts about 0.2 s at both speeds
constexpr int SHARED = 5;                                              // every fifth second is FAR for everyone
constexpr int STAMP = 6;                                               // time and rank in front of every packet
constexpr int DWELL_MS = 400, DWELL_WINDOW_MS = 20000;
constexpr uint32_t FIRST_KHZ = 902750, STEP_KHZ = 500;                  // 902.75 to 927.25 MHz
constexpr uint32_t khz(int ch) { return FIRST_KHZ + STEP_KHZ * ch; }

int symbols(size_t bytes, Speed sp);           // after the preamble
uint32_t airMs(size_t bytes, Speed sp = FAR);

struct Phy {                                   // what the link needs from the radio chip
  virtual void listen(int channel, Speed sp) = 0;
  virtual void send(int channel, Speed sp, const uint8_t* p, size_t n) = 0;       // at once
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
  bool wantsPacket() const { return !outN; }
  bool offer(const uint8_t* p, size_t n, Speed sp = FAR);   // false: the last one is still waiting
  int hopChannel(int k) { return channel(baseSlot, k); }   // where the packet in the air goes for its k-th piece
  void sent(uint32_t ms);
  size_t received(uint32_t ms, uint8_t* p, size_t n);      // at the end of a packet. Moves the contents to the front, returns their length
  void broken(uint32_t ms) { clock(ms); listenNow(); }     // a damaged packet: back to the current channel
  void voice(bool on, bool shared) { fast = on; sharedOnly = on || shared; }   // shared: the other one may already be FAST, so send FAR packets only in the shared seconds
  void search() { searchUntil = now + 180000; }            // look for others with a different rhythm

  bool sending = false; uint32_t packets = 0, probes = 0, deferred = 0, merges = 0;
  int rank() const;                            // 0 GPS now, 1-199 minutes since GPS time, 200+ no GPS time
  uint64_t net() const { return now + offset; }
  int channel(uint64_t slot, int k);
 private:
  Phy& phy; uint32_t key, last32 = 0; uint64_t now = 0; int64_t offset = 0;
  bool gps = false; uint64_t syncAt = 0; uint8_t syncRank = 200;
  uint64_t tuned = ~0ull, baseSlot = 0, holdSince = 0, heardAt = 0, searchUntil = 0, probeAt = 0, waitUntil = 0, replyAt = 0, sentAt = 0; uint32_t sendMs = 0;
  int replies = 0; int64_t replyOff = 0;
  bool leaving = false; int64_t newOffset = 0; uint8_t newRank = 0; uint64_t leaveBy = 0;
  uint8_t out[256]; size_t outN = 0; Speed outSp = FAR, baseSp = FAR; bool fast = false, sharedOnly = false;
  Speed speedAt(uint64_t slot) const { return fast && slot % SHARED ? FAST : FAR; }
  struct Use { uint64_t at = 0; uint16_t ms = 0; uint8_t ch = 0; }; Use used[96]; int usedN = 0;
  uint64_t permBlock = ~0ull; uint8_t perm[CHANNELS];
  void clock(uint32_t ms); void listenNow(); bool allowed(uint64_t slot, size_t n, Speed sp = FAR); void transmit(uint64_t slot, Speed sp, const uint8_t* p, size_t n);
  void adopt(int64_t off, uint8_t r); static int64_t dist(int64_t a) { return a < 0 ? -a : a; }
};
}  // namespace hop
