#include "link.h"
#include "parity.h"

namespace hop {
static uint32_t sum32(const uint8_t* p, size_t n) {       // CRC-32
  static uint32_t t[256]; if (!t[1]) for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? c >> 1 ^ 0xEDB88320u : c >> 1; t[i] = c; }
  uint32_t c = ~0u; while (n--) c = c >> 8 ^ t[(c ^ *p++) & 255]; return ~c;
}
int symbols(size_t n, Speed sp) { int bits = 8 * (int)n - 4 * SF[sp] + 28 + 16, per = 4 * (SF[sp] - (sp == LONG ? 2 : 0)); int k = bits > 0 ? (bits + per - 1) / per : 0; return 8 + k * 5; }
uint32_t airMs(size_t n, Speed sp) { return (uint32_t)((PREAMBLE[sp] + 4.25 + symbols(n, sp)) * SYMBOL_MS[sp] + 0.999); }
static uint32_t mix(uint32_t h) { h ^= h >> 16; h *= 0x7feb352d; h ^= h >> 15; h *= 0x846ca68b; return h ^ h >> 16; }

static void shuffle(uint8_t* perm, uint32_t s) { for (int i = 0; i < CHANNELS; i++) perm[i] = i; for (int i = CHANNELS - 1; i > 0; i--) { s = mix(s + 0x9E3779B9u); int j = s % (i + 1); uint8_t t = perm[i]; perm[i] = perm[j]; perm[j] = t; } }

// FAR: an order that is shuffled every 10 minutes. The place where a packet starts moves 47 on with every FAR second, and the packet goes on from there.
// Then the parts of a voice message follow each other every 3 s. With a random order most of them had to wait for the 0.4 s limit, 8 s each on average.
int Link::channel(uint64_t slot, int k) {
  uint64_t f = slot - slot / LONG_EVERY, block = slot / 600; if (block != permBlock) { shuffle(perm, mix(key ^ mix((uint32_t)block) ^ 0x46415221u)); permBlock = block; }
  return perm[(47 * (f % CHANNELS) + k) % CHANNELS];
}

// LONG has its own order, shuffled every 10 minutes. A packet walks through it from a place that moves 28 on with every LONG second.
// With that step, two copies of a text and the next two 12 s later never need the same channel, so nobody waits for the 0.4 s limit.
int Link::longChannel(uint64_t slot, int k) {
  uint64_t m = slot / LONG_EVERY, block = m / 200; if (block != longBlock) { shuffle(longPerm, mix(key ^ 0x4C4F4E47u ^ mix((uint32_t)block))); longBlock = block; }
  return longPerm[(28 * (m % CHANNELS) + 11 * (slot % LONG_EVERY) + k) % CHANNELS];
}

// FAST and CLEAR walk through an order of their own, with a fixed number of channels for each second. A channel comes back after 10 to 12 s,
// so it is used at most twice in 20 s, for 0.2 s (FAST) or 0.1 s (CLEAR) each time. Speech never has to wait for the 0.4 s limit.
int Link::walkChannel(uint64_t slot, int k, int step) {
  uint64_t f = slot - slot / SHARED - 1, block = f / 400; if (block != clearBlock) { shuffle(clearPerm, mix(key ^ 0x434C4541u ^ mix((uint32_t)block))); clearBlock = block; }
  return clearPerm[(f * step + k) % CHANNELS];
}

void Link::clock(uint32_t ms) { now += (uint32_t)(ms - last32); last32 = ms; }
void Link::begin(uint32_t ms) {
  last32 = ms; now = 1000000; offset = (int64_t)(phy.rnd() % 1000000) * 1000000 + phy.rnd() % 1000000;    // a guess, always below real UTC
  syncAt = lostFrom = now; syncRank = 200; gps = false; search(); probeAt = now + 3000 + phy.rnd() % 1000; listenNow();
}
static constexpr int NEARLY = 24;
int Link::rank() const {
  uint64_t min = (now - syncAt) / 60000;
  if (gps) return min ? (min > 198 ? 199 : 1 + (int)min) : 0;
  if (syncRank == 200) return 200;                           // our own guess: the others follow it
  if (syncRank > 200) return min > 54 ? 255 : 201 + (int)min;
  uint64_t r = syncRank + 1 + min; return r > 199 ? 199 : (int)r;
}
void Link::adopt(int64_t off, uint8_t r) { offset = off; doubt = 0; syncAt = now; syncRank = r >= 200 ? 201 : r; gps = false; }
void Link::gpsTime(uint32_t ms, uint64_t utc) {
  int64_t o = (int64_t)utc - (int64_t)(now + (int32_t)(ms - last32)); bool far = dist(o - offset) > 300;
  if (gps && !far) offset += (o - offset) / 8; else {
    // tell the ones on the old rhythm first
    if (far && rank() > 200 - (syncRank == 200) && heardAt && now - heardAt < 120000 && !leaving) { leaving = true; newOffset = o; newRank = 0; leaveBy = now + 3000; }
    if (!leaving) offset = o; else { newOffset = o; return; }
  }
  gps = true; syncAt = now;
}
// A text that goes out again carries on with the parts that were not sent yet
void Link::carryOn(uint32_t sum) {
  Begun* b = &begun[0]; for (Begun& x : begun) if (x.sum == sum) { b = &x; break; } else if (x.at < b->at) b = &x;
  if (b->sum != sum || now - b->at > 90000) { b->sum = sum; b->next = 0; } b->at = now; part = b->next; b->next = (part + (copy == 3 ? 1 : 2)) % parity::PARTS; textMark = (sum ^ sum >> 5 ^ sum >> 10) & 31;
}
bool Link::offer(const uint8_t* p, size_t n, Speed sp, bool answer, bool twice) { if ((outN && !held) || !n || n + STAMP > 255) return false; held = false; memcpy(out + STAMP, p, n); outN = n + STAMP; outSp = sp; outSince = now; outAnswer = answer; outAck[2] = ackSealed; memcpy(outAck, ackTag, 2); copy = !twice || sp != LONG || n > MAX_TEXT_PACKET ? 0 : n > MAX_TWICE ? 3 : 1; if (copy) { uint32_t c = sum32(p, n); for (int i = 0; i < 4; i++) out[outN++] = c >> 8 * i; carryOn(c); } return true; }
bool Link::offerReply(const uint8_t* p, size_t n, Speed sp) { if (repN || !n || n + STAMP > sizeof rep) return false; memcpy(rep + STAMP, p, n); repN = n + STAMP; repSp = sp; repAgain = sp == LONG; return true; }
bool Link::mayStart(Speed sp, uint64_t slot, int phase, bool reply) {
  if (now < waitUntil) return false;
  if (sp == FAST) return speedAt(slot) == FAST && phase >= 40 && phase <= 900;
  if (sp == LONG && !fast && now < answerUntil) return phase >= 120 && phase <= 600;
  if (reply && sp == FAR && !fast && now < quickUntil) return plan(slot) == FAR && phase >= 60 && phase <= 800;
  return plan(slot) == sp && phase >= startAt && phase <= (sp == LONG ? 600 : 750) && (!sharedOnly || sp == LONG || slot % SHARED == 0);
}
void Link::listenNow() { tuned = net() / SLOT_MS; baseSlot = tuned; holdSince = 0; baseSp = speedAt(tuned); turn = tunedTurn = turnAt(net() % SLOT_MS); if (int c = waitingAt(); c >= 0) { baseSlot = FIXED + c; baseSp = FAR; } phy.listen(pieceChannel(baseSlot, 0, baseSp), baseSp); }

static constexpr int MAX_PIECES = 32;
static int pieces(size_t n, Speed sp, uint16_t* ms) {                  // how long each piece of a packet stays on its channel, on the safe side
  double sym = SYMBOL_MS[sp], left = (PREAMBLE[sp] + 4.25 + symbols(n, sp)) * sym, first = (PREAMBLE[sp] + 4.25 + 1) * sym; int k = 0;   // the chip hops after the first header symbol
  while (left > 0 && k < MAX_PIECES) { double d = sp == CLEAR ? left : k ? HOP_SYMBOLS[sp] * sym : first; if (d > left) d = left; ms[k++] = (uint16_t)(d + 1); left -= d; } return k;
}
bool Link::allowed(uint64_t slot, size_t n, Speed sp) {
  uint16_t ms[MAX_PIECES]; int k = pieces(n, sp, ms), mine[CHANNELS] = {0}; uint64_t at = now;
  for (int i = 0; i < k; i++) { int c = pieceChannel(slot, i, sp), sum = mine[c] += ms[i]; for (Use& u : used) if (u.ms && u.ch == c && at < u.at + DWELL_WINDOW_MS + 200) sum += u.ms; if (sum > DWELL_MS) return false; at += ms[i]; } return true;
}
// A wake-up call needs nearly all the airtime we may use on its channels. A packet that can wait, such as our position, stays off those for a while.
bool Link::inTheWay(uint64_t slot, size_t n, Speed sp) {
  int type = out[STAMP + 2] & 15; if (!dozingN || out[STAMP] != 'M' || now - outSince > 12000) return false;      // 1 and 8: who I am, where I am
  bool first = type == 6 && dozing[0] & 128 && now - outSince < 2500; // a text, tried once without waking them. A voice call cannot wait
  return (type == 1 || type == 8 || first) && touches(slot, n, sp);
}
bool Link::touches(uint64_t slot, size_t n, Speed sp) {        // would this packet use a channel that a call to a sleeping friend needs?
  uint16_t ms[MAX_PIECES]; int k = pieces(n, sp, ms); for (int i = 0; i < k; i++) { int c = pieceChannel(slot, i, sp); for (int d = 0; d < dozingN; d++) { int w = dozing[d] & 127; if (c == w) return true; for (int j = 0; j < 5; j++) if (c == callChannel(w, j)) return true; } } return false;
}
void Link::transmit(uint64_t slot, Speed sp, const uint8_t* p, size_t n, int which) {
  uint8_t b[256]; bool twin = which >= 0; memcpy(b, p, n); if (twin) { if (which) parity::make(p + STAMP, n - STAMP, which, b + STAMP); b[STAMP] = 0x80 | which << 5 | textMark; b[n - 1] = (b[n - 1] & 15) | which << 4 | (textMark & 3) << 6; } uint64_t t = (leaving ? now + newOffset : net()) / 10; for (int i = 0; i < 5; i++) b[i] = t >> 8 * i; b[5] = leaving ? newRank : rank();
  uint16_t ms[MAX_PIECES]; int k = pieces(n, sp, ms); uint64_t at = now; for (int i = 0; i < k; i++) { at += ms[i]; used[usedN].at = at; used[usedN].ms = ms[i]; used[usedN].ch = pieceChannel(slot, i, sp); usedN = (usedN + 1) % 96; }
  if (wantAnswer && n > STAMP && ++silent >= 6) seekUntil = now + 60000;      // no answer six times: perhaps the other one restarted and has another rhythm now
  if ((wantAnswer || twin || n > 100) && !calling && sp != FAST && sp != CLEAR && (b[STAMP] == 'M' || twin) && n >= 20) { memcpy(last.d, p, n); memcpy(last.d, b, STAMP); if (memcmp(lastId, p + STAMP + 3, 10)) { memcpy(lastId, p + STAMP + 3, 10); answerSeen = 0; } memcpy(lastAck, outAck, 3); last.n = n; last.sp = sp; last.id = (uint8_t)slot; last.at = now; }
  baseSlot = slot; sending = true; sentAt = now; baseSp = sp; sendMs = airMs(n, sp); packets++; if (sp == LONG) expectUntil = now + sendMs + 30000; phy.send(pieceChannel(slot, 0, sp), sp, b, n);
}
void Link::sent(uint32_t ms) {
  clock(ms); sending = calling = false; longUntil = baseSp == LONG && wantAnswer ? now + 2300 : 0; if (wantAnswer && answersTill < now + 2300) answersTill = now + 2300;      // the answer comes in our own rhythm: do not wait on a friend's meeting channel now
  if (wantAnswer && !lost() && now >= seekUntil && probeAt < now + 2300) probeAt = now + 2300; wantAnswer = false;      // no search call over the answer
  waitUntil = now + (baseSp == FAST || baseSp == CLEAR ? 10 : 60 + phy.rnd() % 240);
  listenNow();
}

void Link::tick(uint32_t ms) {
  clock(ms);
  if (sending) { if (now - sentAt > sendMs + 1000) sent(ms); return; }         // the chip never said it was done
  if (callStage == 2) { if (now - callAt >= (uint64_t)BURST_MS) { phy.endBurst(); callStage = 3; callAt = now; } return; }
  if (callStage == 3) { if (now - callAt >= (uint64_t)CALL_GAP_MS) { callStage = 0; calling = true; expectUntil = answersTill = now + 12000; if (probeAt < now + 9000) probeAt = now + 9000; if (homeAt < now + 3200) homeAt = now + 3200; wantAnswer = true; transmit(0, LONG, callP, callN); } return; }
  if (burstN && sendBurst(net() / SLOT_MS, net() % SLOT_MS)) return;
  int h = phy.hearing();
  if (h) { if (!holdSince) holdSince = now; if (now - holdSince < (h == 2 ? airMs(255, baseSp) + 40 : baseSp == FAST ? 80u : baseSp == CLEAR ? 15u : baseSp == LONG ? 750u : 260u)) return; }   // let the packet finish
  else holdSince = 0;
  if (callStage == 1 && !h && now >= waitUntil && call()) return;
  uint64_t slot = net() / SLOT_MS; int phase = net() % SLOT_MS;
  if (replies && !leaving && now >= replyAt) {                                 // someone with another rhythm called: answer where they are listening
    int64_t theirs = now + replyOff; int ph = theirs % SLOT_MS;
    if (ph >= 250 && ph <= 650 && theirs / SLOT_MS % LONG_EVERY && now >= waitUntil) { replies--; replyAt = now + 900; uint64_t sl = theirs / SLOT_MS; uint8_t e[STAMP]; if (allowed(sl, STAMP)) { transmit(sl, FAR, e, STAMP); return; } }
  }
  if (slot != tuned || h || baseSp != speedAt(slot) || (baseSp == CLEAR && turnAt(phase) != tunedTurn)) listenNow();
  if (slot != startSlot) { startSlot = slot; startAt = 150 + phy.rnd() % 400; }
  bool window = phase >= 150 && phase <= 700 && now >= waitUntil;
  if (leaving) {
    uint8_t e[STAMP]; if (now >= leaveBy) { leaving = false; merges++; meets++; if (newRank == 0) { offset = newOffset; gps = true; syncAt = now; } else { adopt(newOffset, newRank); heardAt = now; } listenNow(); return; }
    if (window && slot % LONG_EVERY && allowed(slot, STAMP)) { transmit(slot, FAR, e, STAMP); waitUntil = now + 900; } return;
  }
  if (hurtN && !fixN && now >= askAt) { if (hurtTries >= 5) hurtN = 0; else report(); }                      // no repair came: ask again
  if (fixN && mayStart(fixSp, slot, phase)) { if (allowed(slot, fixN, fixSp)) { size_t n = fixN; fixN = 0; wantAnswer = fixAnswer; transmit(slot, fixSp, fix, n); return; } deferred++; waitUntil = now + 200; }
  if (repN && now >= heldRep) {
    if (repSp == FAST && !fast) repSp = FAR; if (repSp == LONG && fast) { repSp = FAR; repAgain = false; }      // there are no LONG seconds while voice is on: waiting for one would block everything else
    if (mayStart(repSp, slot, phase, true)) { if (allowed(slot, repN, repSp)) { size_t n = repN; bool again = repAgain; repAgain = false; if (!again) repN = 0; transmit(slot, repSp, rep, n); if (!repN && asideN) { memcpy(rep, aside, asideN); repN = asideN; repSp = asideSp; asideN = 0; } if (again) { answerUntil = 0; heldRep = now + 1800; } return; } deferred++; waitUntil = now + (repSp == FAST ? 40 : 200); }
  }
  if (copy && fast) { outN = 0; copy = 0; }                                 // voice started: no second copy
  if (outN && copy == 2) {                                                       // the second copy: at the first moment that everyone listens LONG again
    if (now >= copyFrom && plan(slot) == LONG && phase >= 100 && phase <= 600 && allowed(slot, outN, LONG)) { size_t n = outN; outN = 0; copy = 0; wantAnswer = outAnswer; transmit(slot, LONG, out, n, part + 1); }
    return;
  }
  if (outN) {
    if (fast ? outSp == LONG : outSp == FAST) outSp = FAR;                                   // voice mode ended while this one was waiting
    if (mayStart(outSp, slot, phase)) { held = inTheWay(slot, outN, outSp); if (held) { waitUntil = now + 200; return; } if (allowed(slot, outN, outSp)) { 
      if (copy == 1) { transmit(slot, LONG, out, outN, part); copy = 2; copyFrom = now + sendMs + 50; return; }
      size_t n = outN; int w = copy == 3 ? part : -1; copy = 0; outN = 0; wantAnswer = outAnswer; transmit(slot, outSp, out, n, w); return; } deferred++; waitUntil = now + (outSp == FAST ? 40 : 200); }
  }
  if (home < CHANNELS && !sharedOnly && !callStage && !outN && (alone() || now < unsureTill) && now >= homeAt && now >= waitUntil) {
    uint8_t e[STAMP]; bool may = allowed(FIXED + home, STAMP); homeAt = now + (may ? DWELL_WINDOW_MS + 700 + phy.rnd() % 1500 : 500); if (may) { probes++; answersTill = now + 1800; transmit(FIXED + home, FAR, e, STAMP); return; }
  }
  int r = rank(); if ((r >= 200 || r > 60) && waitingAt() < 0) {                                    // our time may be off: call on random channels
    bool lone = alone(), eager = lone && (now < seekUntil || (now < searchUntil && lost()));      // with company, only now and then and at a quiet moment
    if (!sharedOnly && !callStage && (!outN || (eager && outSp == LONG && plan(slot) != LONG)) && now >= probeAt && now >= waitUntil && (lone || (phase > 700 && phase < 740))) {
      probeAt = now + (eager ? 380 + phy.rnd() % 150 : lone ? 5000 + phy.rnd() % 2000 : now < searchUntil + 120000 ? 1200 + phy.rnd() % 800 : 9000 + phy.rnd() % 4000);
      uint8_t e[STAMP]; uint64_t probeSlot; for (int i = 0; i < 3; i++) { probeSlot = (slot - slot % 75 + phy.rnd() % 75); if (probeSlot % LONG_EVERY == 0) probeSlot++; if (int e = doubt / 1000 + 1; doubt && e <= NEARLY && (now - syncAt < 90000 || phy.rnd() % 4)) { if (phy.rnd() & 1) e = (e + 1) / 2; probeSlot = slot + phy.rnd() % (2 * e + 1) - e; }      // our time is nearly right: call around it
        if (!touches(probeSlot, STAMP, FAR)) break; }
      bool taken = false; for (Called& c : called) taken |= now - c.at < 600000 && c.ch == channel(probeSlot, 0);      // keep the channels of our wake calls free
      if (!taken && (probeSlot != slot || doubt) && allowed(probeSlot, STAMP)) { probes++; if (eager) answersTill = now + 1800; transmit(probeSlot, FAR, e, STAMP); }
    }
  }
}

size_t Link::received(uint32_t ms, uint8_t* p, size_t n) {
  clock(ms); holdSince = 0; 
  if (hurtN && n >= STAMP + 26 && p[STAMP] == 'M' && !memcmp(p + STAMP + 6, hurt + STAMP + 6, 3)) hurtN = fixN = 0;      // they have moved on: too late for a repair
  heardAs = baseSp == CLEAR ? FAST : baseSp; bool wasLong = baseSp == LONG; if (n < STAMP) { listenNow(); return 0; }
  uint64_t t = 0; for (int i = 4; i >= 0; i--) t = t << 8 | p[i]; int theirs = p[5], mine = rank();
  int64_t off = (int64_t)(t * 10 + 5) - (int64_t)(now - airMs(n, baseSp)), diff = off - offset; bool same = dist(diff) < 400;
  if (n > STAMP && same) unsureTill = 0;
  if (same && n == STAMP && alone() && mine >= 200) meets++;      // they have come over to our rhythm
  if (n > STAMP || same) heardAt = now; silent = 0; seekUntil = 0;
  if (same) {
    if (n == STAMP && theirs >= 200 && !leaving && !replies && now >= tellFrom) { tellFrom = now + 5000 + phy.rnd() % 3000; replies = 1; replyOff = offset; replyAt = now + phy.rnd() % 900; }      // they are searching and do not know that they have found us
    if (!leaving) { if (theirs < mine) { if (gps) { if (mine > 1) adopt(off, theirs); } else adopt(off, theirs); } else if (theirs == 0 && mine == 0 && dist(diff) > 8) offset += diff / 4; }
  } else {
    bool follow = theirs < 200 ? theirs < mine : mine >= 200 && off > offset;            // GPS time wins, then the older rhythm
    if (outN && outSp == LONG && copy != 2 && baseSp == FAR) { if (copy) { outN -= 4; copy = 0; } outSp = FAR; }      // the search calls have used up the airtime for a LONG packet, and FAR reaches them
    if (!leaving) { if (!(follow && heardAt && now - heardAt < 120000 && mine > 200)) meets++; unsureTill = now + 90000; answersTill = now + 15000; if (homeAt > now + 3000) homeAt = now + 3000; } if (follow && !leaving) {
      if (heardAt && now - heardAt < 120000 && mine > 200) { leaving = true; newOffset = off; newRank = theirs; leaveBy = now + 3000; } else { merges++; adopt(off, theirs); heardAt = now; replies = 3; replyOff = off; replyAt = now + phy.rnd() % 900; }      // and let them know, or a lone one goes on searching
    } else if (!follow && !leaving) { replies = 2; replyOff = off; replyAt = now + phy.rnd() % 900; }
  }
  waitUntil = now + (baseSp == FAST || baseSp == CLEAR ? 15 : 20 + phy.rnd() % 120);
  if (n > STAMP) longUntil = 0;
  if (wasLong && n > STAMP) answerUntil = now + 1700;
  quickUntil = !wasLong && n > STAMP && same && dist(diff) < 60 && !leaving && now >= unsureTill ? now + 1500 : 0;
  if (wasLong && n > STAMP + 4 && partIn(p, n) >= 0) { listenNow(); return whole(p, n); }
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
bool Link::mine(uint32_t n) const { for (uint32_t x : me) if (x == n) return true; return false; }
size_t Link::damaged(uint32_t ms, uint8_t* p, size_t n) {
  clock(ms); holdSince = 0; Speed sp = baseSp; uint8_t id = (uint8_t)baseSlot; heardAs = sp; size_t r = 0; torn = false;
  if (sp == CLEAR) { listenNow(); return 0; }
  if (sp == FAST && n > STAMP + 14 && p[STAMP] == 'M' && (p[STAMP + 2] & 15) == 0) { listenNow(); torn = true; memmove(p, p + STAMP, n - STAMP); return n - STAMP; }   // live speech: use what is good
  if (sp != FAST && n >= STAMP + 3) {
    bool twin = sp == LONG && n >= STAMP + 15 && p[STAMP] != REPORT && p[STAMP] != REPAIR; r = twin && p[STAMP] != 'M' ? 0 : control(p, n, false);
    if (!r && last.n && now - last.at < 30000 && n == STAMP + 14u) {  // is it the answer we are waiting for? We know most of its bytes, so a part of them is enough
      const uint8_t* q = last.d + STAMP; const uint8_t* a = p + STAMP; uint8_t w[14] = {'M', 'z', (uint8_t)((q[2] & 0xF0) | 7), q[6], q[7], q[8], q[3], q[4], q[5], lastAck[0], lastAck[1], q[11], q[12], 255}; int same = 0;      // what one answer lost may be in the next one
      for (int i = 0; i < 13; i++) { if (i != 9 && i != 10 && a[i] == w[i]) answerSeen |= 1 << i; same += answerSeen >> i & 1; }
      if (same >= 6 && (answerSeen >> 11 & 3) == 3 && (!lastAck[2] || (a[9] == w[9] && a[10] == w[10]))) { memcpy(p, w, 14); r = 14; guessedAnswers++; }       // the check value itself has to be whole, or anyone could fake a tick
    }
    if (!r && twin && (partIn(p, n) >= 0 || keeps(n))) {
      heardAt = now; int w = partIn(p, n); r = join(p, n); if (!r) { if (w >= 0 && !(w & 1) && n <= STAMP + MAX_TWICE + 4) awaitSecond(n); listenNow(); return 0; }
      longUntil = 0; listenNow(); return r == (size_t)-1 ? 0 : r;
    }
    if (!r && n >= STAMP + 26 && p[STAMP] == 'M' && (mine(number(p + STAMP + 3)) || ((p[STAMP + 2] & 15) == 15 && mine(number(p + STAMP + 18))))) {      // for us, or for us to pass on
      memcpy(hurt, p, n); hurtN = n; hurtSp = sp; hurtId = id; hurtTries = 0; hurtAt = now; fixN = 0; report(); r = (size_t)-1;
    }
  }
  if (r) { heardAt = now; longUntil = 0; if (sp == LONG) answerUntil = now + 1700; waitUntil = now + 20 + phy.rnd() % 80; }
  listenNow(); return r == (size_t)-1 ? 0 : r;
}

// ---------------------------------------------------------------- live speech
bool Link::wantsBurst() {                       // from 0.25 s before a FAST second until just after it began
  if (!fast || burstN || sending) return false; uint64_t s = net() / SLOT_MS; int ph = net() % SLOT_MS; if (ph >= 750) s++; else if (ph > 120) return false;
  if (plan(s) != FAST || s == lastBurst) return false; if (!clearOut && !allowed(s, 255, FAST)) { lastBurst = s; burstsLate++; return false; } burstSlot = s; return true;      // a channel is used up: one second later
}
void Link::addBurst(const uint8_t* p, size_t n, Speed sp) { if (burstN >= TURNS || n + STAMP > 255) return; lastBurst = burstSlot; burstSp = sp; burstI = 0; Burst& b = burst_[burstN++]; memcpy(b.d + STAMP, p, n); b.n = n + STAMP; }
bool Link::sendBurst(uint64_t slot, int phase) {      // true: nothing else may go out now
  if (slot < burstSlot) return false; if (slot > burstSlot || !fast) { burstsLost += burstN - burstI; burstN = 0; return false; }
  if (burstSp == FAST) {
    if (phase < TURN_START) return true; if (phase > 330) { burstsLost++; burstN = 0; return false; }
    if (!allowed(slot, burst_[0].n, FAST)) { deferred++; return true; }
    burstN = 0; transmit(slot, FAST, burst_[0].d, burst_[0].n); return true;
  }
  while (burstI < burstN && phase > burstI * TURN_MS + TURN_START + 35) { burstI++; burstsLost++; }
  if (burstI >= burstN) { burstN = 0; return false; }
  if (phase < burstI * TURN_MS + TURN_START) return true;
  turn = burstI; Burst& b = burst_[burstI++]; if (!allowed(slot, b.n, CLEAR)) burstsLost++; else transmit(slot, CLEAR, b.d, b.n); if (burstI >= burstN) burstN = 0; return true;
}

// ---------------------------------------------------------------- two copies of a text
uint64_t Link::nextLong() const {               // when the second copy starts at the latest, if the first one ended now
  uint64_t t = net(), s = t / SLOT_MS; if (t % SLOT_MS > 540) s++; while (plan(s) != LONG) s++; return now + (int64_t)(s * SLOT_MS + 620 - t);
}
// Stay quiet while the second copy is on its way. It ends the wait as soon as it is in.
void Link::awaitSecond(size_t n) { if (fast) { waitUntil = now + 20 + phy.rnd() % 120; return; } waitUntil = nextLong() + airMs(n, LONG) + 50; answerUntil = waitUntil + 1700; }
void Link::got(const uint8_t* p, size_t l) { memcpy(done.d, p, l); uint32_t c = sum32(p, l); for (int i = 0; i < 4; i++) done.d[l + i] = c >> 8 * i; done.n = l; done.at = now; }
size_t Link::whole(uint8_t* p, size_t n) {
  int w = partIn(p, n); size_t l = n - STAMP - 4; bool first = !(w & 1) && l <= MAX_TWICE; if (l < 3 || l > MAX_TEXT_PACKET) return 0; if (w) { size_t r = join(p, n); if (!r && first) awaitSecond(n); return r == (size_t)-1 ? 0 : r; }      // a calculated part, and all of it: enough
  int mark = p[STAMP] & 31; memmove(p, p + STAMP, l); p[0] = 'M'; uint32_t c = sum32(p, l); got(p, l);
  if (first) { awaitSecond(n); doneSum = c; doneUntil = waitUntil + 2000; } for (Kept& k : kept) if (k.n == l && (k.id < 0 || (k.id & 31) == mark)) k.n = 0;
  return l;
}
// Keeps this copy and works out the text from all copies, see parity.h. A checksum decides if it is right. 0: not yet, -1: it was here already
size_t Link::join(uint8_t* p, size_t n) {
  size_t l = n - STAMP - 4; if (l > MAX_TEXT_PACKET || l < 3) return 0;
  // The first byte tells which part it is and has a mark of the text. Half of that is in the last half byte too, in case the first byte is damaged
  int head = partIn(p, n) >= 0 ? p[STAMP] & 0x7F : -1, tail = p[n - 1] >> 4, id = head; auto tailOf = [](int h) { return h >> 5 | (h & 3) << 2; };
  if (head < 0 || tailOf(head) != tail) { bool known = false; for (Kept& k : kept) known |= head >= 0 && k.n == l && now - k.at < 90000 && (k.id & 31) == (head & 31); if (!known) id = -1 - tail; }
  int slot = 0; for (int i = 0; i < COPIES; i++) { if (!kept[i].n) { slot = i; break; } if (kept[i].at < kept[slot].at) slot = i; }
  Kept& own = kept[slot]; own.n = l; own.at = now; own.id = id; memcpy(own.d, p + STAMP, l + 4);
  auto partOf = [](int id) { return id >= 0 ? id >> 5 : -1 - id & 3; }; auto mark = [](int id) { return id >= 0 ? id & 3 : -1 - id >> 2; }; int w = partOf(id);
  Kept* all[COPIES]; int many = 0; for (Kept& k : kept) if (k.n == l && now - k.at < 90000 && mark(k.id) == mark(id) && (k.id < 0 || id < 0 || (k.id & 31) == (id & 31))) { int i = many++; for (; i && all[i - 1]->at > k.at; i--) all[i] = all[i - 1]; all[i] = &k; }
  // All of them, and if that does not work fewer and fewer of the oldest: those may belong to another text
  uint8_t t[MAX_TEXT_PACKET + 4]; parity::Copy c[COPIES]; for (int use = many; use > 0; use--) {
    for (int i = 0; i < use; i++) { Kept* k = all[many - use + i]; c[i] = {k->d, partOf(k->id)}; } if (!parity::solve(c, use, l + 4, t)) continue;
    t[0] = 'M'; uint32_t sum = t[l] | t[l + 1] << 8 | t[l + 2] << 16 | (uint32_t)t[l + 3] << 24; bool right = false;
    for (int v = 0; v < 16 && !right; v++) { t[1] = (t[1] & 0xF0) | v; right = !((sum32(t, l) ^ sum) & 0x0FFFFFFF); }      // the parts do not cover this half byte and the last one
    if (!right) continue;
    uint32_t s = sum32(t, l); for (int i = 0; i < many; i++) all[i]->n = 0; answerUntil = now + 1700; waitUntil = now + 20 + phy.rnd() % 80;
    if (l <= MAX_TWICE && w & 1 && s == doneSum && now < doneUntil) { doneUntil = 0; return (size_t)-1; }
    if (l <= MAX_TWICE && !(w & 1)) { awaitSecond(n); doneSum = s; doneUntil = waitUntil + 2000; }
    joined++; got(t, l); memcpy(p, t, l); return l;
  }
  // One we had already: they did not hear our answer. A quarter of it is enough to be sure, then it can be answered again
  if (done.n == l && now - done.at < 300000 && !(l <= MAX_TWICE && now < doneUntil)) {
    parity::make(done.d, l + 4, w, t); int same = 0; for (size_t i = 3; i < l + 3; i++) same += t[i] == p[STAMP + i];
    if (same * 4 >= (int)l) { own.n = 0; if (l <= MAX_TWICE && !(w & 1)) { awaitSecond(n); doneSum = sum32(done.d, l); doneUntil = waitUntil + 2000; } else { answerUntil = now + 1700; waitUntil = now + 20 + phy.rnd() % 80; } memcpy(p, done.d, l); return l; }
  }
  return 0;
}

// Standby and waking someone
bool Link::wakeCall(int ch, const uint8_t* p, size_t n) { if (callStage || (outN && !held) || n + STAMP > sizeof callP) return false; if (held) { outN = 0; held = false; } memcpy(callP + STAMP, p, n); callN = n + STAMP; callCh = ch % CHANNELS; callStage = 1; callAt = now; return true; }
bool Link::call() {
  // A sleeper listens on its spare channel every SPARE_EVERY sniffs, and a burst covers only one sniff. So each burst on the same channel starts one sniff later
  // in that rhythm than the one before: after SPARE_EVERY bursts one of them must have met it, instead of leaving that to luck.
  Called* mark = nullptr; for (Called& c : called) if (c.ch == callCh && now - c.at < 600000) mark = &c;
  constexpr int ROUND = SNIFF_EVERY_MS * SPARE_EVERY; if (mark && (now - mark->at) % ROUND - SNIFF_EVERY_MS >= 8u) return false;      // not yet: go on listening
  int used20 = 0; for (Use& u : used) if (u.ms && u.ch == callCh && now < u.at + DWELL_WINDOW_MS + 500) used20 += u.ms;
  calling = true; bool ok = used20 + BURST_MS + 8 <= DWELL_MS && allowed(0, callN, LONG); calling = false;
  if (!ok) { deferred++; if (now - callAt > 25000) callStage = 0; else waitUntil = now + 200; return true; }
  used[usedN].at = now + BURST_MS; used[usedN].ms = BURST_MS + 8; used[usedN].ch = callCh; usedN = (usedN + 1) % 96; if (!mark) { mark = &called[calledN]; calledN = (calledN + 1) % 6; mark->ch = callCh; } mark->at = now; calls++; callStage = 2; callAt = now; phy.burst(callCh); return true;
}
size_t Link::receivedCall(uint32_t ms, uint8_t* p, size_t n) {
  clock(ms); if (n < STAMP) return 0; uint64_t t = 0; for (int i = 4; i >= 0; i--) t = t << 8 | p[i];
  adopt((int64_t)(t * 10 + 5) - (int64_t)(now - airMs(n, LONG)), p[5]); heardAt = now; heardAs = LONG; expectUntil = now + 30000; answerUntil = now + 1700; memmove(p, p + STAMP, n - STAMP); return n - STAMP;
}
static constexpr int SLOW_CLOCK = 64;           // the clock that runs during sleep is off by up to 1.5%
void Link::resume(uint32_t ms, int64_t net, uint32_t offMs) { clock(ms); offset = net - (int64_t)now; doubt = 200 + offMs / SLOW_CLOCK; listenNow(); }
void Link::slept(uint32_t ms) { uint64_t from = now; clock(ms); doubt += 200 + (now - from) / SLOW_CLOCK; lostFrom = now; homeAt = now + 6000; sending = calling = leaving = fast = sharedOnly = false; callStage = replies = 0; outN = repN = asideN = fixN = hurtN = 0; copy = 0; for (Kept& k : kept) k.n = 0; heldRep = 0; doneUntil = 0; last.n = 0; longUntil = answerUntil = 0; gps = false; syncRank = 200; syncAt = now; heardAt = 0; silent = 0; seekUntil = 0; searchUntil = now + 30000; probeAt = now + 4000; waitUntil = 0; tuned = ~0ull; }
}  // namespace hop
