#include "link.h"

namespace hop {
int symbols(size_t n, Speed sp) { int bits = 8 * (int)n - 4 * SF[sp] + 28 + 16, per = 4 * (SF[sp] - (sp == LONG ? 2 : 0)); int k = bits > 0 ? (bits + per - 1) / per : 0; return 8 + k * 5; }
uint32_t airMs(size_t n, Speed sp) { return (uint32_t)((PREAMBLE[sp] + 4.25 + symbols(n, sp)) * SYMBOL_MS[sp] + 0.999); }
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
  int at = slot % CHANNELS; return perm[(at + (k ? k <= 11 ? 20 + (k - 1 + 4 * at) % 11 : k <= 22 ? k - 3 : k + 8 : 0)) % CHANNELS];
}

// A LONG packet uses about three channels a second. It walks through all 50 in order, three steps on for every second,
// so messages sent one after the other rarely need the same channel within 20 seconds.
int Link::longChannel(uint64_t slot, int k) {
  int at = slot % CHANNELS; channel(slot, 0); int i = (3 * at + 25) % CHANNELS;
  while (true) { i = (i + 1) % CHANNELS; if (i == at) continue; if (!--k) return perm[i]; }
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
bool Link::offer(const uint8_t* p, size_t n, Speed sp, bool answer) { if (outN || !n || n + STAMP > 255) return false; memcpy(out + STAMP, p, n); outN = n + STAMP; outSp = sp; outAnswer = answer; return true; }
bool Link::offerReply(const uint8_t* p, size_t n, Speed sp) { if (repN || !n || n + STAMP > sizeof rep) return false; memcpy(rep + STAMP, p, n); repN = n + STAMP; repSp = sp; return true; }
bool Link::mayStart(Speed sp, uint64_t slot, int phase) {
  if (now < waitUntil) return false;
  if (sp == FAST) return speedAt(slot) == FAST && phase >= 40 && phase <= 900;
  if (sp == LONG && !fast && now < answerUntil) return phase >= 120 && phase <= 600;
  return plan(slot) == sp && phase >= startAt && phase <= (sp == LONG ? 600 : 750) && (!sharedOnly || slot % SHARED == 0);
}
void Link::listenNow() { tuned = net() / SLOT_MS; baseSlot = tuned; holdSince = 0; baseSp = speedAt(tuned); phy.listen(channel(tuned, 0), baseSp); }

static constexpr int MAX_PIECES = 32;
static int pieces(size_t n, Speed sp, uint16_t* ms) {                  // how long each piece of a packet stays on its channel, on the safe side
  double sym = SYMBOL_MS[sp], left = (PREAMBLE[sp] + 4.25 + symbols(n, sp)) * sym, first = (PREAMBLE[sp] + 4.25 + 1) * sym; int k = 0;   // the chip hops after the first header symbol
  while (left > 0 && k < MAX_PIECES) { double d = k ? HOP_SYMBOLS[sp] * sym : first; if (d > left) d = left; ms[k++] = (uint16_t)(d + 1); left -= d; } return k;
}
bool Link::allowed(uint64_t slot, size_t n, Speed sp) {
  uint16_t ms[MAX_PIECES]; int k = pieces(n, sp, ms), sum[CHANNELS] = {0};
  for (Use& u : used) if (u.ms && now < u.at + DWELL_WINDOW_MS + 500) sum[u.ch] += u.ms;
  for (int i = 0; i < k; i++) { int c = pieceChannel(slot, i, sp); sum[c] += ms[i]; if (sum[c] > DWELL_MS) return false; } return true;
}
void Link::transmit(uint64_t slot, Speed sp, const uint8_t* p, size_t n) {
  uint8_t b[256]; memcpy(b, p, n); uint64_t t = (leaving ? now + newOffset : net()) / 10; for (int i = 0; i < 5; i++) b[i] = t >> 8 * i; b[5] = leaving ? newRank : rank();
  uint16_t ms[MAX_PIECES]; int k = pieces(n, sp, ms); uint64_t at = now; for (int i = 0; i < k; i++) { at += ms[i]; used[usedN].at = at; used[usedN].ms = ms[i]; used[usedN].ch = pieceChannel(slot, i, sp); usedN = (usedN + 1) % 96; }
  if (wantAnswer && !calling && sp != FAST && b[STAMP] == 'M' && n >= 20) { memcpy(last.d, b, n); last.n = n; last.sp = sp; last.id = (uint8_t)slot; last.at = now; }
  baseSlot = slot; sending = true; sentAt = now; baseSp = sp; sendMs = airMs(n, sp); packets++; if (sp == LONG) expectUntil = now + sendMs + 30000; phy.send(pieceChannel(slot, 0, sp), sp, b, n);
}
void Link::sent(uint32_t ms) {
  clock(ms); sending = calling = false; longUntil = baseSp == LONG && wantAnswer ? now + 2300 : 0; wantAnswer = false; waitUntil = now + (baseSp == FAST ? 10 : 60 + phy.rnd() % 240);
  listenNow();
}

void Link::tick(uint32_t ms) {
  clock(ms);
  if (sending) { if (now - sentAt > sendMs + 1000) sent(ms); return; }         // the chip never said it was done
  if (callStage == 2) { if (now - callAt >= (uint64_t)BURST_MS) { phy.endBurst(); callStage = 3; callAt = now; } return; }
  if (callStage == 3) { if (now - callAt >= (uint64_t)CALL_GAP_MS) { callStage = 0; calling = true; heardAt = now; wantAnswer = true; transmit(0, LONG, callP, callN); } return; }
  int h = phy.hearing();
  if (h) { if (!holdSince) holdSince = now; if (now - holdSince < (h == 2 ? airMs(255, baseSp) : baseSp == FAST ? 80u : baseSp == LONG ? 750u : 260u)) return; }   // let the packet finish
  else holdSince = 0;
  if (callStage == 1 && !h && now >= waitUntil) { call(); return; }
  uint64_t slot = net() / SLOT_MS; int phase = net() % SLOT_MS;
  if (replies && !leaving && now >= replyAt) {                                 // someone with another rhythm called: answer where they are listening
    int64_t theirs = now + replyOff; int ph = theirs % SLOT_MS;
    if (ph >= 250 && ph <= 650 && theirs / SLOT_MS % LONG_EVERY && now >= waitUntil) { replies--; replyAt = now + 900; uint64_t sl = theirs / SLOT_MS; uint8_t e[STAMP]; if (allowed(sl, STAMP)) { transmit(sl, FAR, e, STAMP); return; } }
  }
  if (slot != tuned || h || baseSp != speedAt(slot)) listenNow();
  if (slot != startSlot) { startSlot = slot; startAt = 150 + phy.rnd() % 400; }
  bool window = phase >= 150 && phase <= 700 && now >= waitUntil;
  if (leaving) {
    uint8_t e[STAMP]; if (now >= leaveBy) { leaving = false; merges++; if (newRank == 0) { offset = newOffset; gps = true; syncAt = now; } else adopt(newOffset, newRank); listenNow(); return; }
    if (window && slot % LONG_EVERY && allowed(slot, STAMP)) { transmit(slot, FAR, e, STAMP); waitUntil = now + 900; } return;
  }
  if (hurtN && !fixN && now >= askAt) { if (hurtTries >= 5) hurtN = 0; else report(); }                      // no repair came: ask again
  if (fixN && mayStart(fixSp, slot, phase)) { if (allowed(slot, fixN, fixSp)) { size_t n = fixN; fixN = 0; wantAnswer = fixAnswer; transmit(slot, fixSp, fix, n); return; } deferred++; waitUntil = now + 200; }
  if (repN) {
    if (repSp == FAST && !fast) repSp = FAR;
    if (mayStart(repSp, slot, phase)) { if (allowed(slot, repN, repSp)) { size_t n = repN; repN = 0; transmit(slot, repSp, rep, n); return; } deferred++; waitUntil = now + (repSp == FAST ? 40 : 200); }
  }
  if (outN) {
    if (outSp == FAST && !fast) outSp = FAR;                                   // voice mode ended while this one was waiting
    if (mayStart(outSp, slot, phase)) { if (allowed(slot, outN, outSp)) { size_t n = outN; outN = 0; wantAnswer = outAnswer; transmit(slot, outSp, out, n); return; } deferred++; waitUntil = now + (outSp == FAST ? 40 : 200); }
  }
  int r = rank(); if (r >= 200 || r > 60) {                                    // our time may be off: call on random channels
    bool lone = alone(), eager = lone && now < searchUntil;      // with company, only now and then and at a quiet moment
    if (!sharedOnly && !outN && now >= probeAt && now >= waitUntil && (lone || (phase > 700 && phase < 740))) {
      probeAt = now + (eager ? 550 + phy.rnd() % 200 : lone ? 5000 + phy.rnd() % 2000 : 9000 + phy.rnd() % 4000);
      uint8_t e[STAMP]; uint64_t probeSlot = (slot - slot % CHANNELS + phy.rnd() % CHANNELS); if (probeSlot % LONG_EVERY == 0) probeSlot++; if (probeSlot != slot && allowed(probeSlot, STAMP)) { probes++; transmit(probeSlot, FAR, e, STAMP); }
    }
  }
}

size_t Link::received(uint32_t ms, uint8_t* p, size_t n) {
  clock(ms); holdSince = 0; 
  heardAs = baseSp; bool wasLong = baseSp == LONG; if (n < STAMP) { listenNow(); return 0; }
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
  if (n > STAMP) longUntil = 0;
  if (wasLong && n > STAMP) answerUntil = now + 1700;
  Speed how = baseSp; if (size_t k = control(p, n, true)) { listenNow(); if (k == (size_t)-1) return 0; heardAs = how; return k; }
  listenNow();
  memmove(p, p + STAMP, n - STAMP); return n - STAMP;
}

// ---------------------------------------------------------------- repairs
static uint8_t print8(const uint8_t* p, size_t n, uint8_t round) { uint8_t c = 0x5A ^ round * 0x1D;   // a different fingerprint every round, so a wrong chunk that looks right once is caught the next time
  while (n--) { c ^= *p++; for (int i = 0; i < 8; i++) c = c & 0x80 ? c << 1 ^ 0x2F : c << 1; } return c; }
static uint16_t print16(const uint8_t* p, size_t n) { uint16_t c = 0xFFFF; while (n--) { c ^= *p++ << 8; for (int i = 0; i < 8; i++) c = c & 0x8000 ? c << 1 ^ 0x1021 : c << 1; } return c; }
static uint32_t number(const uint8_t* p) { return p[0] | p[1] << 8 | (uint32_t)p[2] << 16; }

// 'D', which packet, which round, one fingerprint for each chunk
void Link::report() {
  size_t c = chunkOf(hurtSp), k = 0; fix[STAMP + k++] = REPORT; fix[STAMP + k++] = hurtId; fix[STAMP + k++] = hurtTries; for (size_t i = 0; i < hurtN; i += c) fix[STAMP + k++] = print8(hurt + i, hurtN - i < c ? hurtN - i : c, hurtTries);
  fixN = STAMP + k; fixSp = hurtSp; fixAnswer = true; hurtTries++; reports++; askAt = now + airMs(fixN, fixSp) + airMs(60, fixSp) + (hurtSp == LONG ? 5000 : 2500);
}
// 'R', which packet, checksum of the whole packet, which chunks, then those chunks
bool Link::answerReport(const uint8_t* p, size_t n) {
  size_t c = chunkOf(last.sp), chunks = (last.n + c - 1) / c; if (!last.n || now - last.at > 60000 || n != STAMP + 3 + chunks || p[STAMP + 1] != last.id) return false;
  uint8_t* o = fix + STAMP; o[0] = REPAIR; o[1] = last.id; uint16_t w = print16(last.d, last.n); o[2] = w; o[3] = w >> 8; size_t m = (chunks + 7) / 8, k = 4 + m; memset(o + 4, 0, m);
  for (size_t i = 0; i < chunks; i++) { size_t at = i * c, l = last.n - at < c ? last.n - at : c; if (print8(last.d + at, l, p[STAMP + 2]) == p[STAMP + 3 + i]) continue; if (STAMP + k + l > 250) break; o[4 + i / 8] |= 1 << i % 8; memcpy(o + k, last.d + at, l); k += l; }
  fixN = STAMP + k; fixSp = last.sp; fixAnswer = true; fixes++; return true;
}
// Puts the new chunks in place. A repair that is itself damaged is used too: the next report shows what is still wrong.
size_t Link::mend(uint8_t* p, size_t n, bool whole) {
  if (!hurtN || n < STAMP + 4 || p[STAMP + 1] != hurtId) return 0;
  size_t c = chunkOf(hurtSp), chunks = (hurtN + c - 1) / c, k = STAMP + 4 + (chunks + 7) / 8; uint16_t want = p[STAMP + 2] | p[STAMP + 3] << 8;
  for (size_t i = 0; i < chunks; i++) if (p[STAMP + 4 + i / 8] >> i % 8 & 1) { size_t l = hurtN - i * c < c ? hurtN - i * c : c; if (k + l > n) break; memcpy(hurt + i * c, p + k, l); k += l; }
  if (print16(hurt, hurtN) == want) { size_t l = hurtN - STAMP; memcpy(p, hurt + STAMP, l); hurtN = 0; rebuilt++; return l; }
  hurtAt = now; report(); return (size_t)-1;
}
size_t Link::control(uint8_t* p, size_t n, bool whole) {     // 0: not a report or repair. -1: dealt with
  if (n < STAMP + 3) return 0;
  if (p[STAMP] == REPORT) return answerReport(p, n) || whole ? (size_t)-1 : 0;
  if (p[STAMP] == REPAIR) { size_t k = mend(p, n, whole); return k ? k : whole ? (size_t)-1 : 0; }
  return 0;
}
size_t Link::damaged(uint32_t ms, uint8_t* p, size_t n) {
  clock(ms); holdSince = 0; Speed sp = baseSp; uint8_t id = (uint8_t)baseSlot; heardAs = sp; size_t r = 0;
  if (sp != FAST && n >= STAMP + 3) {
    r = control(p, n, false);
    if (!r && last.n && now - last.at < 30000 && n == 20) {  // is it the answer we are waiting for? We know most of its bytes, so a part of them is enough
      const uint8_t* q = last.d + STAMP; const uint8_t* a = p + STAMP; uint8_t w[14] = {'M', 'z', (uint8_t)((q[2] & 0xF0) | 7), q[6], q[7], q[8], q[3], q[4], q[5], 0, 0, q[11], q[12], 255}; int same = 0;
      for (int i = 0; i < 13; i++) same += i != 9 && i != 10 && a[i] == w[i];
      if (same >= 5 && (a[2] == w[2] || (a[11] == w[11] && a[12] == w[12]))) { memcpy(p, w, 14); r = 14; guessedAnswers++; }
    }
    if (!r && n >= 30 && p[STAMP] == 'M' && number(p + STAMP + 3) == me) {
      memcpy(hurt, p, n); hurtN = n; hurtSp = sp; hurtId = id; hurtTries = 0; hurtAt = now; fixN = 0; report(); r = (size_t)-1;
    }
  }
  if (r) { heardAt = now; longUntil = 0; if (sp == LONG) answerUntil = now + 1700; waitUntil = now + 20 + phy.rnd() % 80; }
  listenNow(); return r == (size_t)-1 ? 0 : r;
}

// Standby and waking someone
bool Link::wakeCall(int ch, const uint8_t* p, size_t n) { if (callStage || outN || n + STAMP > sizeof callP) return false; memcpy(callP + STAMP, p, n); callN = n + STAMP; callCh = ch % CHANNELS; callStage = 1; callAt = now; return true; }
void Link::call() {
  int used20 = 0; for (Use& u : used) if (u.ms && u.ch == callCh && now < u.at + DWELL_WINDOW_MS + 500) used20 += u.ms;
  calling = true; bool ok = used20 + BURST_MS + 8 <= DWELL_MS && allowed(0, callN, LONG); calling = false;
  if (!ok) { deferred++; if (now - callAt > 25000) callStage = 0; else waitUntil = now + 200; return; }
  used[usedN].at = now + BURST_MS; used[usedN].ms = BURST_MS + 8; used[usedN].ch = callCh; usedN = (usedN + 1) % 96; calls++; callStage = 2; callAt = now; phy.burst(callCh);
}
size_t Link::receivedCall(uint32_t ms, uint8_t* p, size_t n) {
  clock(ms); if (n < STAMP) return 0; uint64_t t = 0; for (int i = 4; i >= 0; i--) t = t << 8 | p[i];
  adopt((int64_t)(t * 10 + 5) - (int64_t)(now - airMs(n, LONG)), p[5]); heardAt = now; heardAs = LONG; expectUntil = now + 30000; answerUntil = now + 1700; memmove(p, p + STAMP, n - STAMP); return n - STAMP;
}
void Link::slept(uint32_t ms) { clock(ms); sending = calling = leaving = fast = sharedOnly = false; callStage = replies = 0; outN = repN = fixN = hurtN = 0; last.n = 0; longUntil = answerUntil = 0; gps = false; syncRank = 200; syncAt = now; heardAt = 0; searchUntil = now + 30000; probeAt = now + 4000; waitUntil = 0; tuned = ~0ull; }
}  // namespace hop
