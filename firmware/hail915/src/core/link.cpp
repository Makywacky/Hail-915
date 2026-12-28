#include "link.h"

namespace hop {
int symbols(size_t n, Speed sp) { int bits = 8 * (int)n - 4 * SF[sp] + 28 + 16, per = 4 * SF[sp]; int k = bits > 0 ? (bits + per - 1) / per : 0; return 8 + k * 5; }
uint32_t airMs(size_t n, Speed sp) { return (uint32_t)((PREAMBLE + 4.25 + symbols(n, sp)) * (1 << SF[sp]) / BW_KHZ + 0.999); }
static uint32_t mix(uint32_t h) { h ^= h >> 16; h *= 0x7feb352d; h ^= h >> 15; h *= 0x846ca68b; return h ^ h >> 16; }

// Every 50 seconds the 50 channels are shuffled again. The later pieces of a packet use channels
// whose own second is at least 20 seconds away.
int Link::channel(uint64_t slot, int k) {
  uint64_t block = slot / CHANNELS;
  if (block != permBlock) {
    uint32_t s = mix(key ^ mix((uint32_t)block) ^ mix((uint32_t)(block >> 32) + 77)); for (int i = 0; i < CHANNELS; i++) perm[i] = i;
    for (int i = CHANNELS - 1; i > 0; i--) { s = mix(s + 0x9E3779B9u); int j = s % (i + 1); uint8_t t = perm[i]; perm[i] = perm[j]; perm[j] = t; }
    permBlock = block;
  }
  int at = slot % CHANNELS; return perm[(at + (k ? 20 + (k - 1 + 4 * at) % 11 : 0)) % CHANNELS];
}

void Link::clock(uint32_t ms) { now += (uint32_t)(ms - last32); last32 = ms; }
void Link::begin(uint32_t ms) {
  last32 = ms; now = 1000000; offset = (int64_t)(phy.rnd() % 1000000) * 1000000 + phy.rnd() % 1000000;    // a guess, always below real UTC
  syncAt = now; syncRank = 200; gps = false; search(); probeAt = now + 3000 + phy.rnd() % 1000; listenNow();
}
int Link::rank() const {
  uint64_t min = (now - syncAt) / 60000;
  if (gps) return min ? (min > 198 ? 199 : 1 + (int)min) : 0;
  if (syncRank == 200) return 200;                           // our own guess: the others follow it
  if (syncRank > 200) return min > 54 ? 255 : 201 + (int)min;
  uint64_t r = syncRank + 1 + min; return r > 199 ? 199 : (int)r;
}
void Link::adopt(int64_t off, uint8_t r) { offset = off; syncAt = now; syncRank = r >= 200 ? 201 : r; gps = false; }
void Link::gpsTime(uint32_t ms, uint64_t utc) {
  int64_t o = (int64_t)utc - (int64_t)(now + (int32_t)(ms - last32)); bool far = dist(o - offset) > 300;
  if (gps && !far) offset += (o - offset) / 8; else {
    // tell the ones on the old rhythm first
    if (far && rank() > 200 - (syncRank == 200) && heardAt && now - heardAt < 120000 && !leaving) { leaving = true; newOffset = o; newRank = 0; leaveBy = now + 3000; }
    if (!leaving) offset = o; else { newOffset = o; return; }
  }
  gps = true; syncAt = now;
}
bool Link::offer(const uint8_t* p, size_t n, Speed sp) { if (outN || !n || n + STAMP > 255) return false; memcpy(out + STAMP, p, n); outN = n + STAMP; outSp = sp; return true; }
void Link::listenNow() { tuned = net() / SLOT_MS; baseSlot = tuned; holdSince = 0; baseSp = speedAt(tuned); phy.listen(channel(tuned, 0), baseSp); }

static int pieces(size_t n, Speed sp, uint16_t* ms) {                  // how long each piece of a packet stays on its channel, on the safe side
  double sym = (1 << SF[sp]) / (double)BW_KHZ; double left = (PREAMBLE + 4.25 + symbols(n, sp)) * sym, first = (PREAMBLE + 4.25 + 8 + HOP_SYMBOLS[sp]) * sym; int k = 0;
  while (left > 0 && k < 16) { double d = k ? HOP_SYMBOLS[sp] * sym : first; if (d > left) d = left; ms[k++] = (uint16_t)(d + 1); left -= d; } return k;
}
bool Link::allowed(uint64_t slot, size_t n, Speed sp) {
  uint16_t ms[16]; int k = pieces(n, sp, ms), sum[CHANNELS] = {0};
  for (Use& u : used) if (u.ms && now - u.at < DWELL_WINDOW_MS + 2000) sum[u.ch] += u.ms;
  for (int i = 0; i < k; i++) { int c = channel(slot, i); sum[c] += ms[i]; if (sum[c] > DWELL_MS) return false; } return true;
}
void Link::transmit(uint64_t slot, Speed sp, const uint8_t* p, size_t n) {
  uint8_t b[256]; memcpy(b, p, n); uint64_t t = (leaving ? now + newOffset : net()) / 10; for (int i = 0; i < 5; i++) b[i] = t >> 8 * i; b[5] = leaving ? newRank : rank();
  uint16_t ms[16]; int k = pieces(n, sp, ms); for (int i = 0; i < k; i++) { used[usedN].at = now; used[usedN].ms = ms[i]; used[usedN].ch = channel(slot, i); usedN = (usedN + 1) % 96; }
  baseSlot = slot; sending = true; sentAt = now; baseSp = sp; sendMs = airMs(n, sp); packets++; phy.send(channel(slot, 0), sp, b, n);
}
void Link::sent(uint32_t ms) {
  clock(ms); sending = false; waitUntil = now + (baseSp == FAST ? 10 : 60 + phy.rnd() % 240);
  listenNow();
}

void Link::tick(uint32_t ms) {
  clock(ms);
  if (sending) { if (now - sentAt > sendMs + 1000) sent(ms); return; }         // the chip never said it was done
  int h = phy.hearing();
  if (h) { if (!holdSince) holdSince = now; if (now - holdSince < (h == 2 ? airMs(255, baseSp) : baseSp == FAST ? 80u : 260u)) return; }   // let the packet finish
  else holdSince = 0;
  uint64_t slot = net() / SLOT_MS; int phase = net() % SLOT_MS;
  if (replies && !leaving && now >= replyAt) {                                 // someone with another rhythm called: answer where they are listening
    int64_t theirs = now + replyOff; int ph = theirs % SLOT_MS;
    if (ph >= 250 && ph <= 650 && now >= waitUntil) { replies--; replyAt = now + 900; uint64_t sl = theirs / SLOT_MS; uint8_t e[STAMP]; if (allowed(sl, STAMP)) { transmit(sl, FAR, e, STAMP); return; } }
  }
  if (slot != tuned || h || baseSp != speedAt(slot)) listenNow();
  bool window = phase >= 150 && phase <= 700 && now >= waitUntil;
  if (leaving) {
    uint8_t e[STAMP]; if (now >= leaveBy) { leaving = false; merges++; if (newRank == 0) { offset = newOffset; gps = true; syncAt = now; } else adopt(newOffset, newRank); listenNow(); return; }
    if (window && allowed(slot, STAMP)) { transmit(slot, FAR, e, STAMP); waitUntil = now + 900; } return;
  }
  if (outN) {
    if (outSp == FAST && !fast) outSp = FAR;                                   // voice mode ended while this one was waiting
    bool may = outSp == FAST ? speedAt(slot) == FAST && phase >= 40 && phase <= 900 && now >= waitUntil : window && (!sharedOnly || slot % SHARED == 0);
    if (may) { if (allowed(slot, outN, outSp)) { size_t n = outN; outN = 0; transmit(slot, outSp, out, n); return; } deferred++; waitUntil = now + (outSp == FAST ? 40 : 200); }
  }
  int r = rank(); if (r >= 200 || r > 60) {                                    // our time may be off: call on random channels
    bool alone = !heardAt || now - heardAt > 60000, eager = alone && now < searchUntil;      // with company, only now and then and at a quiet moment
    if (!sharedOnly && !outN && now >= probeAt && now >= waitUntil && (alone || (phase > 700 && phase < 740))) {
      probeAt = now + (eager ? 550 + phy.rnd() % 200 : alone ? 5000 + phy.rnd() % 2000 : 9000 + phy.rnd() % 4000);
      uint8_t e[STAMP]; uint64_t probeSlot = slot - slot % CHANNELS + phy.rnd() % CHANNELS; if (probeSlot != slot && allowed(probeSlot, STAMP)) { probes++; transmit(probeSlot, FAR, e, STAMP); }
    }
  }
}

size_t Link::received(uint32_t ms, uint8_t* p, size_t n) {
  clock(ms); holdSince = 0; 
  if (n < STAMP) { listenNow(); return 0; }
  uint64_t t = 0; for (int i = 4; i >= 0; i--) t = t << 8 | p[i]; int theirs = p[5], mine = rank();
  int64_t off = (int64_t)(t * 10 + 5) - (int64_t)(now - airMs(n, baseSp)), diff = off - offset; bool same = dist(diff) < 400;
  if (n > STAMP || same) heardAt = now;
  if (same) {
    if (!leaving) { if (theirs < mine) { if (gps) { if (mine > 1) adopt(off, theirs); } else adopt(off, theirs); } else if (theirs == 0 && mine == 0 && dist(diff) > 8) offset += diff / 4; }
  } else {
    bool follow = theirs < 200 ? theirs < mine : mine >= 200 && off > offset;            // GPS time wins, then the older rhythm
    if (follow && !leaving) {
      if (heardAt && now - heardAt < 120000 && mine > 200) { leaving = true; newOffset = off; newRank = theirs; leaveBy = now + 3000; } else { merges++; adopt(off, theirs); }
    } else if (!follow && !leaving) { replies = 2; replyOff = off; replyAt = now + phy.rnd() % 900; }
  }
  waitUntil = now + (baseSp == FAST ? 15 : 20 + phy.rnd() % 120);
  listenNow();
  memmove(p, p + STAMP, n - STAMP); return n - STAMP;
}
}  // namespace hop
