#include "node.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

namespace msg {
// Packet: 'M' 'z' | version+type | to 3 | from 3 | device 2 | seq 2 | wake channel 1 = 14 bytes, then the contents.
static constexpr uint8_t VERSION = 3; static constexpr size_t HEAD = 14;
static void p24(uint8_t* o, uint32_t v) { o[0] = v; o[1] = v >> 8; o[2] = v >> 16; }
static uint32_t g24(const uint8_t* o) { return o[0] | o[1] << 8 | (uint32_t)o[2] << 16; }
static void p16(uint8_t* o, uint16_t v) { o[0] = v; o[1] = v >> 8; }
static uint16_t g16(const uint8_t* o) { return o[0] | o[1] << 8; }
static void p32(uint8_t* o, int32_t v) { p16(o, v & 0xFFFF); p16(o + 2, (uint32_t)v >> 16); }
static int32_t g32(const uint8_t* o) { return (int32_t)((uint32_t)g16(o) | (uint32_t)g16(o + 2) << 16); }
static void copy(char* d, const char* s, size_t max) {      // never cuts a letter such as é in half
  size_t n = strlen(s); if (n > max) { n = max; while (n && ((uint8_t)s[n] & 0xC0) == 0x80) n--; }
  memmove(d, s, n); d[n] = 0;
}
static bool past(uint32_t now, uint32_t when) { return (int32_t)(now - when) >= 0; }

void numberText(uint32_t n, char* o) { snprintf(o, 12, "%03u-%04u", (unsigned)(n / 10000 % 1000), (unsigned)(n % 10000)); }
double metres(const Fix& a, const Fix& b) {
  const double r = 0.017453292519943295e-7; double la = a.lat * r, lb = b.lat * r;
  double x = sin((lb - la) / 2), y = sin((b.lon * r - a.lon * r) / 2);
  double h = x * x + cos(la) * cos(lb) * y * y; return 12742000.0 * asin(sqrt(h > 1 ? 1 : h));
}
double bearing(const Fix& a, const Fix& b) {
  const double r = 0.017453292519943295e-7; double la = a.lat * r, lb = b.lat * r, d = (b.lon - (double)a.lon) * r;
  double g = atan2(sin(d) * cos(lb), cos(la) * sin(lb) - sin(la) * cos(lb) * cos(d)) * 57.29577951308232; return g < 0 ? g + 360 : g;
}
const char* compass8(double d) { static const char* c[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"}; return c[(int)((d + 22.5) / 45) & 7]; }

uint32_t Node::t() { uint32_t v = hal.ms(); return v ? v : 1; }

void Node::begin(uint16_t dev) {
  device = dev; restore(); if (device != dev) device = dev;
  if (!number) newNumber();
  newWakeChannel(); usedAt = t();
  helloAt = t() + 1500 + hal.rnd() % 3000;
  seq = 1 + hal.rnd() % 60000;                // a restart never reuses recent sequence numbers
  // anything that had not arrived before the restart goes out again
  for (int i = 0; i < nContacts; i++) if (contacts[i].state == ASKED) queue(REQUEST, contacts[i].number);
  for (int i = 0; i < nMessages; i++) if (messages[i].state == WAITING) { messages[i].seq = seq; queue(TEXT, messages[i].number, seq++); }
}
void Node::setName(const char* s) { copy(name, s, NAME_LEN); helloAt = t() + 300; touch(); }
void Node::newNumber() { do number = 1000000 + hal.rnd() % (NUMBER_MAX - 1000000 + 1); while (find(number)); numberClash = false; helloAt = t() + 500; touch(); }
Contact* Node::find(uint32_t n) { for (int i = 0; i < nContacts; i++) if (contacts[i].number == n) return &contacts[i]; return nullptr; }
Contact* Node::make(uint32_t n) {
  if (Contact* c = find(n)) return c;
  if (nContacts == MAX_CONTACTS) return nullptr;
  Contact& c = contacts[nContacts++]; c = Contact(); c.number = n; return &c;
}
Contact* Node::add(uint32_t n, const char* called) {
  if (!n || n > NUMBER_MAX || n == number) return nullptr;
  Contact* c = make(n); if (!c) return nullptr;
  if (called && *called) { copy(c->name, called, NAME_LEN); c->renamed = true; }
  if (!c->name[0]) for (int i = 0; i < nNearby; i++) if (nearby[i].number == n) copy(c->name, nearby[i].name, NAME_LEN);
  if (c->state == ASKS_ME) accept(n);         // they already asked you
  else if (c->state != FRIENDS) { c->state = ASKED; queue(REQUEST, n); }
  touch(); return c;
}
bool Node::accept(uint32_t n) { Contact* c = find(n); if (!c || c->state != ASKS_ME) return false; c->state = FRIENDS; queue(ACCEPT, n); touch(); return true; }
void Node::remove(uint32_t n) {
  Contact* c = find(n); if (!c) return;
  drop(REQUEST, n); drop(ACCEPT, n); drop(TEXT, n); drop(STOP, n); queue(REMOVE, n);
  int i = c - contacts; for (; i < nContacts - 1; i++) contacts[i] = contacts[i + 1]; nContacts--;
  int k = 0; for (int j = 0; j < nMessages; j++) if (messages[j].number != n) { if (k != j) messages[k] = messages[j]; k++; } nMessages = k;
  touch();
}
void Node::rename(uint32_t n, const char* s) { Contact* c = find(n); if (!c || !*s) return; copy(c->name, s, NAME_LEN); c->renamed = true; touch(); }
void Node::addMessage(uint32_t n, uint16_t s, Sent st, const char* txt) {
  if (nMessages == MAX_MESSAGES) {            // forget the oldest one that is not still waiting
    int k = 0; while (k < nMessages - 1 && messages[k].state == WAITING) k++;
    if (messages[k].state == WAITING) for (Out& o : out) if (o.used && o.type == TEXT && o.seq == messages[k].seq) o.used = false;
    memmove(&messages[k], &messages[k + 1], (nMessages - k - 1) * sizeof(Message)); nMessages--;
  }
  Message& m = messages[nMessages++]; m.number = n; m.seq = s; m.state = st; m.epoch = hal.epoch(); copy(m.text, txt, TEXT_LEN); touch();
}
bool Node::sendText(uint32_t n, const char* s) {
  Contact* c = find(n); if (!c || c->state != FRIENDS || !*s) return false;
  uint16_t q = seq++; addMessage(n, q, WAITING, s); queue(TEXT, n, q); return true;
}
bool Node::share(uint32_t n, uint32_t sec) {
  Contact* c = find(n); if (!c || c->state != FRIENDS) return false;
  if (!c->sharing && sharingWith() >= MAX_SHARE) return false;
  c->sharing = true; c->shareUntil = sec ? t() + sec * 1000 : 0; if (sec && !c->shareUntil) c->shareUntil = 1;
  drop(STOP, n); posAtMs = 0; touch(false); return true;
}
void Node::stopSharing(uint32_t n) { Contact* c = find(n); if (!c || !c->sharing) return; c->sharing = false; queue(STOP, n); touch(false); }
int Node::sharingWith() const { int k = 0; for (int i = 0; i < nContacts; i++) k += contacts[i].sharing; return k; }
void Node::markRead(uint32_t n) { Contact* c = find(n); if (c && c->unread) { c->unread = 0; touch(); } }
void Node::lookNearby() { nNearby = 0; searches++; queue(WHO, ANYONE); touch(false); }

void Node::queue(Type ty, uint32_t to, uint16_t s) {
  if (ty != TEXT) for (Out& o : out) if (o.used && o.type == ty && o.to == to) { o.tries = 0; o.called = false; o.at = t(); return; }
  for (Out& o : out) if (!o.used) { o.used = true; o.type = ty; o.to = to; o.seq = s ? s : seq++; o.tries = 0; o.called = false; o.at = t(); return; }
  // full: a waiting text stays marked as waiting and loop() queues it when there is room
}
void Node::drop(Type ty, uint32_t to) { for (Out& o : out) if (o.used && o.type == ty && o.to == to) o.used = false; }
bool Node::duplicate(uint32_t f, uint16_t s) {
  for (int i = 0; i < 32; i++) if (seenFrom[i] == f && seenSeq[i] == s) return true;
  seenFrom[seenN] = f; seenSeq[seenN] = s; seenN = (seenN + 1) & 31; return false;
}

void Node::loop() {
  uint32_t now = t();
  for (int i = 0; i < nContacts; i++) {
    Contact& c = contacts[i];
    if (c.sharing && c.shareUntil && past(now, c.shareUntil)) stopSharing(c.number);
    if (c.live && now - c.posAt > 180000) { c.live = false; touch(false); }
  }
  for (int i = 0; i < nMessages; i++) if (messages[i].state == WAITING) {
    bool q = false; for (Out& o : out) q |= o.used && o.type == TEXT && o.seq == messages[i].seq && o.to == messages[i].number;
    if (!q) { queue(TEXT, messages[i].number, messages[i].seq); break; }
  }
  if (dirty && now - dirtyAt > 1500) store();
}

size_t Node::head(uint8_t* o, Type ty, uint32_t to, uint16_t s) {
  o[0] = 'M'; o[1] = 'z'; o[2] = VERSION << 4 | ty; p24(o + 3, to); p24(o + 6, number); p16(o + 9, device); p16(o + 11, s); o[13] = wakeCh; return HEAD;
}
// Voice. One side calls (far mode), the other answers, then both use the fast mode until 20 s after the last clip.
// The clip goes out in parts; the receiver lists which ones it has, and only the missing ones are sent again.
bool Node::voiceMode() { if (fastOn && past(t(), fastUntil)) fastOn = false; return fastOn; }
bool Node::sendClip(uint32_t n, const uint8_t* p, size_t len) {
  Contact* c = find(n); if (!c || c->state != FRIENDS || !len || len > (size_t)MAX_CLIP || clipState == CALLING || clipState == SENDING_FAST || clipState == SENDING_FAR) return false;
  memcpy(clipOut, p, len); clipN = len; clipId = 1 + hal.rnd() % 65535; int k = (len + CLIP_PART - 1) / CLIP_PART; left = k == 32 ? 0xFFFFFFFF : (1u << k) - 1; startRound(); rounds = callTries = 0; clipAt = t(); 
  if (noFastTo == n && !past(t(), noFastUntil)) clipState = SENDING_FAR; else clipState = voiceMode() && clipTo == n ? SENDING_FAST : CALLING;
  if (clipState == SENDING_FAST) fastUntil = t() + 45000;
  gotAny = false; clipTo = n; touch(false); return true;
}
size_t Node::clipPacket(uint8_t* o, uint32_t now) {
  if (clipState != CALLING && clipState != SENDING_FAST && clipState != SENDING_FAR) return 0;
  if (clipState == SENDING_FAST && !voiceMode()) { clipState = SENDING_FAR; rounds = 0; startRound(); clipAt = now + 1000; touch(false); }
  if (!past(now, clipAt)) return 0;
  if (clipState == CALLING) {
    if (callTries >= 6) { clipState = SENDING_FAR; startRound(); touch(false); return 0; }
    callTries++; clipAt = now + 3000 + hal.rnd() % 1000; mode = pick(find(clipTo), callTries - 1); answer = true; return head(o, VOICE_ON, clipTo, clipId);
  }
  if (!round) {                               // no list came back
    if (++rounds >= (clipState == SENDING_FAST ? (gotAny ? 7 : 4) : 16)) { if (clipState == SENDING_FAST) { fastOn = false; noFastTo = clipTo; noFastUntil = now + 300000; return 0; } clipState = FAILED; touch(false); return 0; }
    round = left & (0 - left);                // ask again with one missing part
  }
  int i = 0; while (!(round >> i & 1)) i++;
  round &= ~(1u << i); int k = (clipN + CLIP_PART - 1) / CLIP_PART; size_t l = i == k - 1 ? clipN - i * CLIP_PART : CLIP_PART, n = head(o, VOICE, clipTo, seq++);
  p16(o + n, clipId); o[n + 2] = i | (round ? 0 : 0x80); o[n + 3] = k; memcpy(o + n + 4, clipOut + i * CLIP_PART, l); bool quick = clipState == SENDING_FAST; mode = quick ? M_FAST : M_FAR;
  if (!round) { clipWait = quick ? 2600 : 9000; clipAt = now + 60000; }   // the wait starts when this part has left
  return n + 4 + l;
}
// Clearly strong a moment ago: the quicker FAR mode, with every sixth try in LONG. Otherwise LONG.
bool Node::near(const Contact* c) { return c && c->heard && t() - c->heardAt < 120000 && c->rssi > -112; }
uint8_t Node::pick(const Contact* c, int tries) { return near(c) ? (tries % 6 == 5 ? M_LONG : M_FAR) : M_LONG; }
void Node::beingRepaired() { int i = lastOut >= 0 ? lastOut : lastTry; if (i < 0 || !out[i].used) return; uint32_t w = t() + 11000; if (lastOut >= 0) { if (lastWait < 11000) lastWait = 11000; } else if ((int32_t)(w - out[i].at) > 0) out[i].at = w; }
size_t Node::nextReply(uint8_t* o) {
  mode = M_FAR; if (!ready()) return 0;
  size_t n; if (enterFast == 2) { enterFast = 0; fastOn = true; fastUntil = t() + 45000; }   // our answer to a voice call has left, now we may switch
  if (nAck) {
    if (enterFast == 1 && nAck == 1) enterFast = 2;
    n = head(o, ACK, ackTo[0], ackSeq[0]); mode = ackMode[0]; nAck--; memmove(ackMode, ackMode + 1, nAck); memmove(ackTo, ackTo + 1, nAck * 4); memmove(ackSeq, ackSeq + 1, nAck * 2); sentPackets++; return n;
  }
  if (gotFor) {                               // tell the sender which parts we have
    size_t n = head(o, VOICE_GOT, gotFor, seq++); p16(o + n, gotId); p32(o + n + 2, gotMap); gotFor = 0; mode = voiceMode() ? M_FAST : M_FAR; return n + 6;
  }
  return 0;
}
size_t Node::nextPacket(uint8_t* o) {
  mode = M_FAR; answer = twice = false; if (!ready()) return 0;
  uint32_t now = t(); size_t n;
  if (lastOut >= 0) { lastTry = lastOut; if (out[lastOut].used) out[lastOut].at = now + lastWait; lastOut = -1; }   // the previous packet has just left
  if (clipWait) { clipAt = now + clipWait; clipWait = 0; }
  if (nAck) return 0;
  if ((n = clipPacket(o, now))) { sentPackets++; return n; }
  Out* best = nullptr; for (Out& x : out) if (x.used && past(now, x.at) && (!best || (int32_t)(best->at - x.at) > 0)) best = &x;
  if (best) {
    Out& x = *best; Contact* c = x.to == ANYONE ? nullptr : find(x.to);
    // asleep, or silent for so long that they must be in standby by now: wake them first
    if (c && !x.called && (c->asleep || (c->heard ? now - c->heardAt > 170000 : x.tries > 0))) {
      x.called = true; x.at = now + 9000; callCh = c->wakeCh < WAKE_CHANNELS && c->calls % 3 == 0 ? c->wakeCh : homeChannel(x.to); c->calls++; c->calling = true; touch(false);
      lastOut = &x - out; lastWait = 6500; mode = M_CALL; sentPackets++; return head(o, WAKE, x.to, seq++);
    }
    x.called = false; n = head(o, x.type, x.to, x.seq);
    mode = x.type == TEXT || near(c) ? pick(c, x.tries) : x.tries & 1 ? M_LONG : M_FAR;
    if (x.type == REQUEST || x.type == ACCEPT) { size_t l = strlen(name); memcpy(o + n, name, l); n += l; }
    if (x.type == TEXT) {
      Message* m = nullptr; for (int i = 0; i < nMessages; i++) if (messages[i].number == x.to && messages[i].seq == x.seq && messages[i].state == WAITING) m = &messages[i];
      if (!m) { x.used = false; return 0; }
      size_t l = strlen(m->text); memcpy(o + n, m->text, l); n += l;
    }
    x.tries++;
    // 2.4 s, 3 s, 4 s, 7 s ... then every 2 and later 10 minutes (texts and requests wait until the friend is back in range)
    uint32_t w = (x.tries < 8 ? 1800 + (300u << x.tries) : x.tries < 12 ? 120000 : 600000) + (mode == M_LONG ? 2500 + 40 * (uint32_t)n : 0); x.at = now + w + hal.rnd() % (w / 2);
    if (near(c) && x.tries < 14 && w > 5000) { x.at = now + 4000 + hal.rnd() % 2000 + (mode == M_LONG ? 40 * (uint32_t)n : 0); }   // they were here a moment ago: probably interference, so keep at it
    if (c && c->calling && x.tries < 24) x.at = now + 6000 + hal.rnd() % 2000 + (mode == M_LONG ? 40 * (uint32_t)n : 0);   // keep calling for a few minutes
    // LONG texts go out twice, then there is time for the answer, then twice again: one round takes 12 s. After 12 rounds only now and then
    twice = x.type == TEXT && mode == M_LONG && n <= (size_t)MAX_TWICE; if (twice && x.tries < 12) x.at = now + 5500 + 33 * (uint32_t)n + hal.rnd() % 1500;   // counted from the start of the second copy
    if (x.type == WHO) x.used = false;
    if (x.type == SLEEPING) { x.at = now + 1200; if (x.tries >= 2) x.used = false; }
    if ((x.type == REMOVE || x.type == STOP) && x.tries >= 6) x.used = false;
    answer = x.to != ANYONE; if (x.used) { lastOut = &x - out; lastWait = x.at - now; }
    sentPackets++; return n;
  }
  if (int k = sharingWith()) if (fix.ok) {
    double moved = metres(fix, lastSent); uint32_t gap = now - posAtMs;
    if (!posAtMs || gap > 60000 || (gap > posGap && moved > 15)) {
      n = head(o, POSITION, ANYONE, seq++); p32(o + n, fix.lat); p32(o + n + 4, fix.lon); o[n + 8] = fix.kmh; o[n + 9] = fix.battery; n += 10;
      for (int i = 0; i < nContacts && k; i++) if (contacts[i].sharing) { p24(o + n, contacts[i].number); n += 3; k--; }
      bool lost = false; for (int i = 0; i < nContacts; i++) lost |= contacts[i].sharing && (!contacts[i].heard || now - contacts[i].heardAt > 90000);
      mode = lost && ++broadcasts % 3 == 0 ? M_LONG : M_FAR; posAtMs = now; posGap = 9000 + hal.rnd() % 5000; lastSent = fix; sentPackets++; return n;
    }
  }
  if (past(now, helloAt)) {
    helloAt = now + 240000 + hal.rnd() % 120000; if (!visible) return 0;
    n = head(o, HELLO, ANYONE, seq++); size_t l = strlen(name); memcpy(o + n, name, l); mode = ++broadcasts & 1 ? M_FAR : M_LONG; sentPackets++; return n + l;
  }
  return 0;
}

void Node::received(const uint8_t* p, size_t n, int rssi, uint8_t how) {
  if (n < HEAD || n > (size_t)MAX_PACKET || p[0] != 'M' || p[1] != 'z' || p[2] >> 4 != VERSION) return;
  Type ty = Type(p[2] & 15); uint32_t to = g24(p + 3), from = g24(p + 6); uint16_t dev = g16(p + 9), s = g16(p + 11);
  const uint8_t* b = p + HEAD; size_t l = n - HEAD; uint32_t now = t(); gotPackets++;
  if (from == number) {                       // someone else has your number
    if (dev == device) return;
    if (!nContacts && device > dev) newNumber(); else if (!numberClash) { numberClash = true; touch(false); }
    return;
  }
  if (!from || from > NUMBER_MAX) return;
  char txt[TEXT_LEN + 1]; size_t tl = l > (size_t)TEXT_LEN ? (size_t)TEXT_LEN : l; memcpy(txt, b, tl); txt[tl] = 0; for (size_t i = 0; i < tl; i++) if ((uint8_t)txt[i] < 32) txt[i] = ' ';
  Contact* c = find(from);
  if (c) {
    if (p[13] < WAKE_CHANNELS) c->wakeCh = p[13];
    bool night = ty == SLEEPING; c->asleep = night;
    if (!night && (c->calling || !c->heard || now - c->heardAt > 20000))  // back in range: send what is waiting now, not at the next retry
      for (Out& o : out) if (o.used && o.to == from && (o.tries > 1 || o.called || c->calling)) { o.at = now + 100 + hal.rnd() % 700; o.tries = 0; o.called = false; }
    if (!night) c->calling = false;
    if (c->state == FRIENDS && ty != HELLO && ty != POSITION && !night) used();
    c->heard = true; c->heardAt = now; c->rssi = rssi; c->device = dev; changed++;
  }
  auto theirName = [&](Contact* k) { if (k && l && !k->renamed && strncmp(k->name, txt, NAME_LEN)) { copy(k->name, txt, NAME_LEN); touch(); } };

  if (ty == SLEEPING) return;
  if (ty == HELLO) {
    theirName(c); int i = 0; while (i < nNearby && nearby[i].number != from) i++;
    if (i == nNearby) { if (nNearby < MAX_NEARBY) nNearby++; else { i = 0; for (int j = 1; j < nNearby; j++) if ((int32_t)(nearby[i].at - nearby[j].at) > 0) i = j; } }
    nearby[i].number = from; nearby[i].at = now; nearby[i].rssi = rssi; copy(nearby[i].name, txt, NAME_LEN); touch(false); return;
  }
  if (ty == WHO) { if (visible) { uint32_t w = now + 200 + hal.rnd() % 2500; if ((int32_t)(helloAt - w) > 0) helloAt = w; } return; }
  if (ty == POSITION) {
    if (!c || c->state != FRIENDS || l < 10) return;
    for (size_t i = 10; i + 3 <= l; i += 3) if (g24(b + i) == number) {
      c->pos.lat = g32(b); c->pos.lon = g32(b + 4); c->pos.kmh = b[8]; c->pos.battery = b[9]; c->pos.ok = true; c->posAt = now; c->live = true; touch(false);
    }
    return;
  }
  if (to != number) return;
  if (ty == VOICE) {
    if (!c || c->state != FRIENDS || l < 5) return;
    uint16_t id = g16(b); int i = b[2] & 0x7F, k = b[3]; size_t m = l - 4;
    if (k < 1 || k > CLIP_PARTS || i >= k || m > (size_t)CLIP_PART || (i < k - 1 && m != (size_t)CLIP_PART)) return;
    if (inFrom != from || inId != id || inParts != k) { inFrom = from; inId = id; inParts = k; inGot = 0; inN = 0; inDone = false; }
    if (fastOn) fastUntil = now + 45000;
    if (!inDone) { memcpy(clipIn + i * CLIP_PART, b + 4, m); inGot |= 1u << i; if (i == k - 1) inN = i * CLIP_PART + m; }
    bool all = inGot == (k == 32 ? 0xFFFFFFFF : (1u << k) - 1);
    if (all && !inDone) { inDone = true; if (fastOn) fastUntil = now + 20000; hal.clip(from, clipIn, inN); touch(false); }
    if (all || b[2] & 0x80) { gotFor = from; gotId = id; gotMap = inGot; }
    return;
  }
  if (ty == VOICE_GOT) {
    if (l < 6 || from != clipTo || g16(b) != clipId || (clipState != SENDING_FAST && clipState != SENDING_FAR)) return;
    if (fastOn) fastUntil = now + 45000;
    left &= ~(uint32_t)g32(b + 2); rounds = 0; gotAny = true; clipAt = now; startRound(); if (!left) { clipState = ARRIVED; if (fastOn) fastUntil = now + 20000; } touch(false); return;
  }
  if (ty == ACK) {
    if (clipState == CALLING && from == clipTo && s == clipId) { clipState = SENDING_FAST; fastOn = true; fastUntil = now + 45000; clipAt = now + 200; rounds = 0; startRound(); touch(false); return; }
    for (Out& o : out) if (o.used && o.to == from && o.seq == s) {
      if (o.type == TEXT) for (int i = 0; i < nMessages; i++) if (messages[i].number == from && messages[i].seq == s && messages[i].state == WAITING) { messages[i].state = DELIVERED; touch(); }
      o.used = false;
    }
    return;
  }
  if ((ty == TEXT || ty == VOICE_ON) && (!c || c->state != FRIENDS)) return;   // strangers cannot write to you, and get no tick
  if (ty == REQUEST && !c && nContacts == MAX_CONTACTS) return;
  if (nAck < 8) { ackTo[nAck] = from; ackMode[nAck] = how; ackSeq[nAck++] = s; }
  if (ty == WAKE) return;                     // the answer is all they need
  if (ty == VOICE_ON) { if (!fastOn) enterFast = 1; else fastUntil = now + 45000; return; }
  if (duplicate(from, s)) return;             // the answer got lost: answer again, do nothing twice
  switch (ty) {
    case REQUEST:
      if (!c) { c = make(from); c->state = ASKS_ME; c->heard = true; c->heardAt = now; c->rssi = rssi; c->device = dev; }
      else if (c->state == ASKED) { c->state = FRIENDS; drop(REQUEST, from); queue(ACCEPT, from); }   // you asked each other
      else if (c->state == FRIENDS) queue(ACCEPT, from);                                             // they lost their list
      theirName(c); touch(); break;
    case ACCEPT: if (c && c->state == ASKED) { c->state = FRIENDS; drop(REQUEST, from); touch(); } theirName(c); break;
    case REMOVE: if (c) { drop(TEXT, from); drop(ACCEPT, from); drop(STOP, from); drop(REQUEST, from); c->state = NONE; c->sharing = c->live = false; c->pos.ok = false;
        for (int i = 0; i < nMessages; i++) if (messages[i].number == from && messages[i].state == WAITING) { memmove(&messages[i], &messages[i + 1], (nMessages - i - 1) * sizeof(Message)); nMessages--; i--; }
        touch(); } break;
    case TEXT: addMessage(from, s, INCOMING, txt); if (c->unread < 99) c->unread++; break;
    case STOP: if (c) { c->live = false; c->pos.ok = false; touch(false); } break;
    default: break;
  }
}

// Standby
// A call after a burst on the spare channel hops over fixed channels. The agreed one is never among them, so one blocked channel cannot stop both ways in.
void Node::newWakeChannel() { uint8_t h = homeChannel(number); bool bad; do { wakeCh = hal.rnd() % WAKE_CHANNELS; bad = wakeCh == h; for (int k = 0; k < 5; k++) bad |= wakeCh == (h + 25 + 7 * k) % WAKE_CHANNELS; } while (bad); }
bool Node::restful(uint32_t after) {
  uint32_t now = t(); bool busy = nAck || sharingWith() || fastOn || gotFor || clipState == CALLING || clipState == SENDING_FAST || clipState == SENDING_FAR;
  for (Out& o : out) if (o.used && (int32_t)(o.at - now) < 15000) busy = true;
  return now - usedAt >= after && !busy && ready();
}
bool Node::readyToSleep(uint32_t after) {
  if (!restful(after)) return false;
  if (!saidNight) { saidNight = true; queue(SLEEPING, ANYONE); return false; }
  return true;
}
uint32_t Node::sleepFor() { for (Out& o : out) if (o.used && o.type != SLEEPING) return 600000; return 6 * 3600000u; }
void Node::wokeUp(bool byPerson) {
  uint32_t now = t(); saidNight = false; if (byPerson) usedAt = now; else usedAt = now - STANDBY_AFTER + 40000;     // only here to try again: back to sleep soon
  newWakeChannel(); helloAt = now + 2500 + hal.rnd() % 1500; for (Out& o : out) if (o.used) { o.at = now + 500; o.called = false; if (o.tries > 7) o.tries = 7; }
}
bool Node::wakesMe(const uint8_t* p, size_t n) {
  if (n < HEAD || p[0] != 'M' || p[1] != 'z' || p[2] != (VERSION << 4 | WAKE) || g24(p + 3) != number) return false;
  Contact* c = find(g24(p + 6)); if (c && c->state != NONE) return true;
  uint32_t now = t(); if (strangerAt && now - strangerAt < 600000) return false; strangerAt = now; return true;   // someone new, at most every 10 minutes
}

// Saved state: a small header, contacts, then messages. Kept field by field so later versions can still read it.
struct SavedContact { uint32_t number; uint16_t device; uint8_t state, renamed, unread; char name[NAME_LEN + 1]; };
struct SavedHead { uint32_t magic, number; uint16_t nC, nM; char name[NAME_LEN + 1]; uint8_t visible; };
static constexpr uint32_t MAGIC = 0x317A4D53;
void Node::store() {
  dirty = false; size_t sz = sizeof(SavedHead) + nContacts * sizeof(SavedContact) + nMessages * sizeof(Message);
  uint8_t* buf = (uint8_t*)calloc(1, sz); if (!buf) return;
  SavedHead* h = (SavedHead*)buf; h->magic = MAGIC; h->number = number; h->nC = nContacts; h->nM = nMessages; memcpy(h->name, name, sizeof name); h->visible = visible;
  uint8_t* q = buf + sizeof *h;
  for (int i = 0; i < nContacts; i++, q += sizeof(SavedContact)) { SavedContact s; memset(&s, 0, sizeof s); Contact& c = contacts[i]; s.number = c.number; s.device = c.device; s.state = c.state; s.renamed = c.renamed; s.unread = c.unread; memcpy(s.name, c.name, sizeof s.name); memcpy(q, &s, sizeof s); }
  memcpy(q, messages, nMessages * sizeof(Message)); hal.save(buf, sz); free(buf);
}
void Node::restore() {
  size_t max = sizeof(SavedHead) + MAX_CONTACTS * sizeof(SavedContact) + MAX_MESSAGES * sizeof(Message); uint8_t* buf = (uint8_t*)malloc(max); if (!buf) return;
  size_t n = hal.load(buf, max); SavedHead h; if (n >= sizeof h) memcpy(&h, buf, sizeof h);
  if (n >= sizeof h && h.magic == MAGIC && h.nC <= MAX_CONTACTS && h.nM <= MAX_MESSAGES && n == sizeof h + h.nC * sizeof(SavedContact) + h.nM * sizeof(Message)) {
    number = h.number; memcpy(name, h.name, sizeof name); name[NAME_LEN] = 0; visible = h.visible; nContacts = h.nC; nMessages = h.nM; uint8_t* q = buf + sizeof h;
    for (int i = 0; i < nContacts; i++, q += sizeof(SavedContact)) { SavedContact s; memcpy(&s, q, sizeof s); Contact& c = contacts[i]; c = Contact(); c.number = s.number; c.device = s.device; c.state = Friend(s.state); c.renamed = s.renamed; c.unread = s.unread; memcpy(c.name, s.name, sizeof c.name); c.name[NAME_LEN] = 0; }
    memcpy(messages, q, nMessages * sizeof(Message));
  }
  free(buf);
}
}  // namespace msg
