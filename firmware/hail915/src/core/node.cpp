#include "node.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

namespace msg {
// Packet: 'M' 'z' | version+type | to 3 | from 3 | device 2 | seq 2 | wake channel 1 = 14 bytes, then the contents.
static constexpr uint8_t VERSION = 4; static constexpr size_t HEAD = 14;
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
  if (ty != TEXT) for (Out& o : out) if (o.used && o.type == ty && o.to == to) { o.tries = 0; o.called = o.mesh = false; o.at = t(); return; }
  for (Out& o : out) if (!o.used) { o.used = true; o.mesh = o.carried = false; o.next = 0; o.type = ty; o.to = to; o.seq = s ? s : seq++; o.tries = 0; o.called = false; o.at = t(); return; }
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
    if (c.live && now - c.posAt > (c.hops ? 480000u : 180000u)) { c.live = false; touch(false); }
  }
  for (int i = 0; i < nMessages; i++) if (messages[i].state == WAITING) {
    bool q = false; for (Out& o : out) q |= o.used && o.type == TEXT && o.seq == messages[i].seq && o.to == messages[i].number;
    if (!q) { queue(TEXT, messages[i].number, messages[i].seq); break; }
  }
  talkLoop(now);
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
  if (p != clipOut) memcpy(clipOut, p, len); clipN = len; clipId = 1 + hal.rnd() % 65535; int k = (len + CLIP_PART - 1) / CLIP_PART; left = k == 32 ? 0xFFFFFFFF : (1u << k) - 1; startRound(); rounds = callTries = 0; clipAt = t(); 
  if (noFastTo == n && !past(t(), noFastUntil)) clipState = SENDING_FAR; else clipState = voiceMode() && clipTo == n ? SENDING_FAST : CALLING;
  if (clipState == SENDING_FAST) fastUntil = t() + 45000;
  gotAny = false; clipTo = n; touch(false); return true;
}
size_t Node::clipPacket(uint8_t* o, uint32_t now) {
  if (clipState != CALLING && clipState != SENDING_FAST && clipState != SENDING_FAR) return 0;
  if (clipState == SENDING_FAST && !voiceMode()) { clipState = SENDING_FAR; rounds = 0; startRound(); clipAt = now + 1000; touch(false); }
  if (!past(now, clipAt)) return 0;
  if (clipState == CALLING && callFirst(find(clipTo), now)) { callTries++; clipAt = now + 9000; return head(o, WAKE, clipTo, seq++); }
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
    if (ackVia[0]) n = meshHead(o, ACK, 0, ackTo[0], number, device, ackSeq[0], ackVia[0]); else n = head(o, ACK, ackTo[0], ackSeq[0]);
    mode = ackMode[0]; nAck--; memmove(ackVia, ackVia + 1, nAck * 4); memmove(ackMode, ackMode + 1, nAck); memmove(ackTo, ackTo + 1, nAck * 4); memmove(ackSeq, ackSeq + 1, nAck * 2); sentPackets++; return n;
  }
  if (nBack && !fastOn) { Back b = back[0]; nBack--; memmove(back, back + 1, nBack * sizeof(Back)); mode = b.how; sentPackets++; passedOn++; return meshHead(o, ACK, b.hops, b.to, b.from, 0, b.seq, b.next); }
  if (tellTo && past(t(), tellAt)) {          // how well we hear them
    size_t n = head(o, VOICE_GOT, tellTo, seq++); o[n] = tellId; o[n + 1] = tellWant; o[n + 2] = tellPct; o[n + 3] = tellAgain ? 1 : 0; mode = tellAgain ? M_FAST : M_FAR; if (tellAgain && --tellAgain) tellAt = t() + 1300; else tellTo = 0; return n + 4;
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
  if (lastPass >= 0) { if (pass[lastPass].used) pass[lastPass].at = now + lastWait; lastPass = -1; }
  if (nAck || nBack) return 0;
  if (talking == REACHING && past(now, talkAt)) {
    if (callTries >= 6) { talking = SILENT; if (!pressed) toClip(); else talkAt = now; }
    else if (callFirst(find(talkTo), now)) { callTries++; talkAt = now + 9000; sentPackets++; return head(o, WAKE, talkTo, seq++); }
    else { callTries++; talkAt = now + 60000; clipWait = 0; talkWait = 2000 + hal.rnd() % 800; { Contact* c = find(talkTo); mode = c && c->heard && now - c->heardAt < 120000 && c->rssi > -124 && callTries % 3 ? M_FAR : pick(c, callTries - 1); } if (mode == M_LONG) talkWait += 1500; answer = true; n = head(o, VOICE_ON, talkTo, talkId); o[n++] = 1; sentPackets++; return n; }
  }
  if (talkWait) { talkAt = now + talkWait; talkWait = 0; }
  if (talking != SILENT || talkFrom) return 0;                                    // texts wait until the talking is over
  if ((n = clipPacket(o, now))) { sentPackets++; return n; }
  Out* best = nullptr; for (Out& x : out) if (x.used && past(now, x.at) && (!best || (int32_t)(best->at - x.at) > 0)) best = &x;
  Pass* help = nullptr; if (!fastOn) for (Pass& x : pass) if (x.used && past(now, x.at) && (!help || (int32_t)(help->at - x.at) > 0)) help = &x;
  if (help && (!best || (int32_t)(best->at - help->at) > 0)) return passPacket(o, *help, now);
  if (best) {
    Out& x = *best; Contact* c = x.to == ANYONE ? nullptr : find(x.to);
    // Through others: when they are known to be there, or every second try when the friend is silent, or after four tries to one who was here a moment ago
    if (x.to != ANYONE && !x.called && x.mesh && x.tries && !x.carried) silent(x.next);
    bool route = c && c->meshAt && now - c->meshAt < 1800000 && company(x.to, 170000); for (Path& r : paths) route |= r.dest == x.to && now - r.at < 900000; bool here = c && c->heard && now - c->heardAt < 120000 && !c->asleep;
    if (x.to != ANYONE && !x.called) { x.mesh = here ? x.tries >= 4 && x.tries & 1 : route ? x.tries % 3 != 2 : x.tries & 1; if (x.type == WHO || x.type == SLEEPING || (!company(x.to, 6 * 3600000u) && (here || x.tries % 4 != 3))) x.mesh = false; }     // nobody else known: only now and then
    if (x.to != ANYONE && x.mesh) {
      bool known = false; if (!x.called) x.next = nextHop(x.to, 0, 0, x.tries, known); else known = x.next != ANYONE;
      if (!x.called && mustCall(x.next)) { x.called = true; x.at = now + 9000; lastOut = &x - out; lastWait = 6500; return callNear(o, x.next); }
      x.called = false; n = meshHead(o, x.type, 0, x.to, number, device, x.seq, x.next);
      if (x.type == REQUEST || x.type == ACCEPT) { size_t l = strlen(name); memcpy(o + n, name, l); n += l; }
      if (x.type == TEXT) {
        Message* m = nullptr; for (int i = 0; i < nMessages; i++) if (messages[i].number == x.to && messages[i].seq == x.seq && messages[i].state == WAITING) m = &messages[i];
        if (!m) { x.used = false; return 0; } size_t l = strlen(m->text); memcpy(o + n, m->text, l); n += l;
      }
      mode = modeTo(x.next, x.tries); twice = mode == M_LONG && n <= (size_t)MAX_TWICE; x.tries++; x.carried = false;
      // long enough to hear someone pass it on. Once we do, meshIn() waits for the answer from the far end
      uint32_t w = (mode == M_LONG ? 5500 + 33 * (uint32_t)n : 1500) + (known ? 6000 : company(x.to, 600000) ? 13000 : 1000); if (x.tries >= 12) w += x.tries < 20 ? 120000 : 600000;
      if ((x.type == REMOVE || x.type == STOP) && x.tries >= 6) x.used = false;
      x.at = now + w + hal.rnd() % 4000; answer = true; if (x.used) { lastOut = &x - out; lastWait = x.at - now; } sentPackets++; return n;
    }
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
  if (sharingWith() && fix.ok) {                // now and then through the others, for friends who are out of our own reach
    int origins = 1; for (Path& r : paths) origins += r.dest && now - r.at < 300000; bool far = false;
    for (int i = 0; i < nContacts; i++) far |= contacts[i].sharing && (!contacts[i].heard || now - contacts[i].heardAt > 60000);
    if (far && company(0, 180000) && (!meshPosAt || now - meshPosAt > 60000u + 15000u * origins)) {
      n = meshHead(o, POSITION, 0, ANYONE, number, device, seq++, ANYONE); p32(o + n, fix.lat); p32(o + n + 4, fix.lon); o[n + 8] = fix.kmh; o[n + 9] = fix.battery; n += 10;
      int k = MAX_SHARE; for (int i = 0; i < nContacts && k; i++) if (contacts[i].sharing) { p24(o + n, contacts[i].number); n += 3; k--; }
      mode = ++meshPos % 3 == 0 ? M_LONG : M_FAR; meshPosAt = now + hal.rnd() % 8000; sentPackets++; return n;
    }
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
  bool torn = how & 0x80; how &= 0x7F; if (torn && (n < HEAD || (p[2] & 15) != TALK)) return;
  if (n < HEAD || n > (size_t)MAX_PACKET || p[0] != 'M' || p[1] != 'z' || p[2] >> 4 != VERSION) return;
  Type ty = Type(p[2] & 15); uint32_t to = g24(p + 3), from = g24(p + 6); uint16_t dev = g16(p + 9), s = g16(p + 11);
  const uint8_t* b = p + HEAD; size_t l = n - HEAD; uint32_t now = t(); gotPackets++;
  if (ty == MESH) { if (!viaNow) meshIn(p, n, rssi, how); return; }
  if (ty == TALK) { talkIn(p, n, rssi, torn); return; }
  if (from == number) {                       // someone else has your number
    if (dev == device) return;
    if (!nContacts && device > dev) newNumber(); else if (!numberClash) { numberClash = true; touch(false); }
    return;
  }
  if (!from || from > NUMBER_MAX) return;
  if (!viaNow) { heardFrom(from, rssi, p[13], ty == SLEEPING); if (ty == ACK) arrivedAt(to, from, s); }
  char txt[TEXT_LEN + 1]; size_t tl = l > (size_t)TEXT_LEN ? (size_t)TEXT_LEN : l; memcpy(txt, b, tl); txt[tl] = 0; for (size_t i = 0; i < tl; i++) if ((uint8_t)txt[i] < 32) txt[i] = ' ';
  Contact* c = find(from);
  if (c && viaNow) {                          // it came through others: they are there, but not in our own reach
    if (!c->lastSeen() || now - c->lastSeen() > 120000) for (Out& o : out) if (o.used && o.to == from && o.tries > 1) { o.at = now + 300 + hal.rnd() % 2000; o.tries = 0; o.called = false; }
    c->hops = hopsNow; c->meshAt = now; c->calling = false; if (c->state == FRIENDS && ty != POSITION) used(); changed++;
  } else if (c) {
    if (p[13] < WAKE_CHANNELS) c->wakeCh = p[13];
    bool night = ty == SLEEPING; c->asleep = night;
    if (!night && (c->calling || !c->heard || now - c->heardAt > 20000))  // back in range: send what is waiting now, not at the next retry
      for (Out& o : out) if (o.used && o.to == from && (o.tries > 1 || o.called || c->calling)) { o.at = now + 100 + hal.rnd() % 700; o.tries = 0; o.called = false; }
    if (!night) c->calling = false;
    if (c->state == FRIENDS && ty != HELLO && ty != POSITION && !night) used();
    c->heard = true; c->heardAt = now; c->rssi = rssi; c->device = dev; c->hops = 0; changed++;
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
    if (how == M_FAR) fastOn = false; if (fastOn) fastUntil = now + 45000;                       // they gave up on the fast mode
    if (!inDone) { memcpy(clipIn + i * CLIP_PART, b + 4, m); inGot |= 1u << i; if (i == k - 1) inN = i * CLIP_PART + m; }
    bool all = inGot == (k == 32 ? 0xFFFFFFFF : (1u << k) - 1);
    if (all && !inDone) { inDone = true; if (fastOn) fastUntil = now + 20000; lastClip = id; char s[40]; snprintf(s, sizeof s, "%cVoice message, %d s", VOICE_MARK, (int)(inN * 8 / 1300)); addMessage(from, id, INCOMING, s); if (c->unread < 99) c->unread++; used(); hal.clip(from, clipIn, inN); touch(); }
    if (all || b[2] & 0x80) { gotFor = from; gotId = id; gotMap = inGot; }
    return;
  }
  if (ty == VOICE_GOT && l == 4) { if (from == talkTo) talkGot(b); return; }
  if (ty == VOICE_GOT) {
    if (l < 6 || from != clipTo || g16(b) != clipId || (clipState != SENDING_FAST && clipState != SENDING_FAR)) return;
    if (fastOn) fastUntil = now + 45000;
    left &= ~(uint32_t)g32(b + 2); rounds = 0; gotAny = true; clipAt = now; startRound(); if (!left) { clipState = ARRIVED; if (fastOn) fastUntil = now + 20000; } touch(false); return;
  }
  if (ty == ACK) {
    if (talking == REACHING && from == talkTo && s == talkId) { talking = LIVE; fastOn = true; fastUntil = now + 60000; talkAt = reportAt = now; talkWait = 0; touch(false); return; }
    if (clipState == CALLING && from == clipTo && s == clipId) { clipState = SENDING_FAST; fastOn = true; fastUntil = now + 45000; clipAt = now + 200; rounds = 0; startRound(); touch(false); return; }
    for (Out& o : out) if (o.used && o.to == from && o.seq == s) {
      if (o.type == TEXT) for (int i = 0; i < nMessages; i++) if (messages[i].number == from && messages[i].seq == s && messages[i].state == WAITING) { messages[i].state = DELIVERED; touch(); }
      o.used = false;
    }
    return;
  }
  if ((ty == TEXT || ty == VOICE_ON) && (!c || c->state != FRIENDS)) return;   // strangers cannot write to you, and get no tick
  if (ty == REQUEST && !c && nContacts == MAX_CONTACTS) return;
  if (nAck < 8) { ackVia[nAck] = viaNow; ackTo[nAck] = from; ackMode[nAck] = how; ackSeq[nAck++] = s; }
  if (ty == WAKE) return;                     // the answer is all they need
  if (ty == VOICE_ON && l) expectAt = now | 1;
  if (ty == VOICE_ON) { if (!fastOn) enterFast = 1; else fastUntil = now + 45000; return; }
  if (duplicate(from, s)) return;             // the answer got lost: answer again, do nothing twice
  switch (ty) {
    case REQUEST:
      if (!c) { c = make(from); c->state = ASKS_ME; if (viaNow) { c->hops = hopsNow; c->meshAt = now; } else { c->heard = true; c->heardAt = now; c->rssi = rssi; } c->device = dev; }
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

// ---------------------------------------------------------------- live speech
// TALK contents: which talk 1 | flags 1 | time of the first frame 2 | check of the header (FAR) or number of frames in the burst (CLEAR) 1 | frames.
// flags: 1 clear, 2 the next burst is clear, 4 the end, 8 this packet repairs one lost other, 16.. which of the burst.
// FAR frames are followed by one check for every two frames, so a damaged packet still gives what is good in it.
static uint8_t check8(const uint8_t* p, size_t n, uint8_t c = 0xA7) { while (n--) { c ^= *p++; for (int i = 0; i < 8; i++) c = c & 0x80 ? c << 1 ^ 0x2F : c << 1; } return c; }
bool Node::callFirst(const Contact* c, uint32_t now) {        // asleep, or silent for long: wake them
  if (!c || (wakeAt_ && now - wakeAt_ < 25000) || !(c->asleep || (c->heard && now - c->heardAt > 170000))) return false; wakeAt_ = now | 1; Contact* k = find(c->number); callCh = k->wakeCh < WAKE_CHANNELS && k->calls % 3 == 0 ? k->wakeCh : homeChannel(k->number); k->calls++; k->calling = true; mode = M_CALL; return true;
}
bool Node::talkStart(uint32_t n) {
  Contact* c = find(n); if (!c || c->state != FRIENDS || busyTalking() || talkFrom) return false; uint32_t now = t(); used();
  if (tellTo) { tellTo = 0; tellAgain = 0; hurry = true; }
  said.clear(); clipN = 0; pressed = true; saidEnd = false; keepable = true; liveFrames = 0; burstK = -1; talkTo = n; talkId = 1 + hal.rnd() % 255; callTries = 0; talkAt = reportAt = now; talkEnd = NOT_YET; talkWait = 0; wakeAt_ = 0; clipState = NO_CLIP;
  if (wantFrom != n || now - wantAt > 120000) wantClear = false;
  talking = voiceMode() && (lastHearFrom == n || clipTo == n || lastTalkTo == n) ? LIVE : REACHING; if (talking == LIVE) fastUntil = now + 60000; lastTalkTo = n; touch(false); return true;
}
Quality Node::quality() { return talking == LIVE && wantClear && liveFrames >= 6 ? CLEARQ : FARQ; }    // the first half second is always FAR, that is how they listen
void Node::talkFrame(Quality q, const uint8_t* d, bool quiet) {
  if (!pressed) return; used(); if (q != FARQ) keepable = false; if (keepable) { if (clipN + 13 <= (size_t)MAX_CLIP) { memcpy(clipOut + clipN, d, 13); clipN += 13; } else keepable = false; }
  if (talking == SILENT) return; if (talking == LIVE) liveFrames++; if (quiet && said.n > (q ? 30 : 22)) return; said.add(q, d);      // lagging behind: leave out the pauses between words
}
void Node::talkStop() {                         // under 0.3 s: only touched
  if (!pressed) return; pressed = false; if (talking == REACHING && clipN < 4 * 13 && keepable) talking = SILENT; else if (talking == SILENT) toClip(); touch(false);
}
// They could not hear it live: send it as a clip, piece by piece until all is there.
void Node::toClip() {
  talking = SILENT; said.clear(); if (!keepable || clipN < 13) { talkEnd = TOO_FAR; touch(false); return; }
  fastOn = false; noFastTo = talkTo; noFastUntil = t() + 60000; talkEnd = sendClip(talkTo, clipOut, clipN) ? AS_CLIP : TOO_FAR; touch(false);
}
size_t Node::nextTalk(uint8_t* o, uint8_t& how) {
  uint32_t now = t(); if (talking == CHECKING && now - talkAt > 0x7FFFFFFF && endsLeft && burstK < 0) {      // no word from them: say once more that it is over
    endsLeft--; burstK = 1000; size_t n = head(o, TALK, talkTo, 0); o[n] = talkId; o[n + 1] = 4; p16(o + n + 2, said.clock); o[n + 4] = check8(o + n, 4, check8(o, HEAD)); how = 1; sentPackets++; return n + 5; }
  if (talking != LIVE || saidEnd) { burstK = -1; return 0; }
  if (burstK < 0) { int k = said.same(); bool clear = said.n && said.at(0).q; if (!said.n && pressed) return 0; if (!said.n && !pressed) k = 0;
    int most = clear ? CLEAR_FRAMES * CLEAR_PACKETS : FAR_FRAMES; burstFrames = k > most ? most : k; burstPackets = clear ? (burstFrames + CLEAR_FRAMES - 1) / CLEAR_FRAMES + 1 : 1; burstK = 0; memset(parity, 0, sizeof parity); }
  if (burstK >= burstPackets) { said.drop(burstFrames); burstK = -1; if (!said.n && !pressed) { saidEnd = true; endsLeft = 4; talking = CHECKING; talkAt = now + 9000; } return 0; }
  bool clear = burstFrames && said.at(0).q, fix_ = clear && burstK == burstPackets - 1; Quality nextQ = said.n > burstFrames ? Quality(said.at(burstFrames).q) : pressed ? quality() : FARQ; bool end = !pressed && said.n == burstFrames;
  size_t n = head(o, TALK, talkTo, 0); int at = clear ? burstK * CLEAR_FRAMES : 0; o[n] = talkId; o[n + 1] = clear | nextQ << 1 | end << 2 | fix_ << 3 | burstK << 4; uint16_t when = burstFrames ? said.at(fix_ ? 0 : at).at : said.clock; p16(o + n + 2, when); uint8_t* d = o + n + 5; sentPackets++; fastUntil = now + 60000;
  if (clear) {
    o[n + 4] = burstFrames; how = 3; if (fix_) { memcpy(d, parity, sizeof parity); burstK++; return n + 5 + sizeof parity; }
    int k = burstFrames - at; if (k > CLEAR_FRAMES) k = CLEAR_FRAMES; for (int i = 0; i < k; i++) memcpy(d + i * 45, said.at(at + i).d, 45); for (int i = 0; i < k * 45; i++) parity[i] ^= d[i]; burstK++; return n + 5 + k * 45;
  }
  how = 1; o[n + 4] = check8(o + n, 4, check8(o, HEAD)); for (int i = 0; i < burstFrames; i++) memcpy(d + i * 13, said.at(i).d, 13); size_t l = burstFrames * 13; for (int i = 0; i < burstFrames; i += 2) d[l + i / 2] = check8(d + i * 13, (i + 1 < burstFrames ? 2 : 1) * 13); burstK++; return n + 5 + l + (burstFrames + 1) / 2;
}
void Node::hearFrames(Quality q, uint16_t at, const uint8_t* d, int k) { for (int i = 0; i < k; i++) { hal.sound(q, at + i * speech::UNITS[q], d + i * speech::BYTES[q]); hadUnits += speech::UNITS[q]; } }
void Node::talkIn(const uint8_t* p, size_t n, int rssi, bool torn) {
  const uint8_t* b = p + HEAD; uint32_t from = g24(p + 6), now = t(); if (n < HEAD + 5 || g24(p + 3) != number || from == number) return; uint8_t fl = b[1]; bool clear = fl & 1; uint16_t at = g16(b + 2); size_t l = n - HEAD - 5; const uint8_t* d = b + 5;
  if (!clear && check8(b, 4, check8(p, HEAD)) != b[4]) return; if (clear && torn) return;
  Contact* c = find(from); if (!c || c->state != FRIENDS || (talking != SILENT && talking != CHECKING)) return;
  if (talkFrom != from || hearId != b[0]) {
    if (from == lastHearFrom && b[0] == lastHearId && !talkFrom && ended && now - lastHearAt < 60000) return;             // that one has ended
    if (talkFrom) hearStop(now); if (talking == CHECKING) { talking = SILENT; talkEnd = HEARD; }
    talkFrom = from; hearId = b[0]; ear = false; gotEnd = false; if (b[0] != lastHearId || from != lastHearFrom) hadUnits = 0; gotUnits = hadUnits; hadAt = at; toldAt = now - 60000; partHave = 0; flipAt = now; talkRssi = rssi; hal.hear(from); touch(false);
  }
  expectAt = 0; used(); heardTalk = now; flipAt = now; ear = fl & 2; talkRssi = (talkRssi * 3 + rssi) / 4; fastOn = true; fastUntil = now + 45000; c->heard = true; c->heardAt = now; c->rssi = rssi;
  if (!clear) {
    int k = 0; while (k < FAR_FRAMES && (size_t)((k + 1) * 13 + (k + 2) / 2) <= l) k++; for (int i = 0; i < k; i += 2) { int m = i + 1 < k ? 2 : 1; if (!torn || check8(d + i * 13, m * 13) == d[k * 13 + i / 2]) hearFrames(FARQ, at + i * 4, d + i * 13, m); }
    endAt = at + k * 4;
  } else {
    int which = fl >> 4 & 7, total = b[4]; bool fix_ = fl & 8; uint16_t base = fix_ ? at : at - which * CLEAR_FRAMES * 3; if (which > CLEAR_PACKETS || total > CLEAR_FRAMES * CLEAR_PACKETS || l > sizeof part[0]) return;
    if (!partHave || partAt != base) { partHave = 0; partAt = base; partTotal = total; } int slot = fix_ ? CLEAR_PACKETS : which; if (partHave >> slot & 1) return; memset(part[slot], 0, sizeof part[0]); memcpy(part[slot], d, l); partHave |= 1 << slot;
    if (!fix_) hearFrames(CLEARQ, at, d, l / 45); int need = (total + CLEAR_FRAMES - 1) / CLEAR_FRAMES, miss = -1, k = 0; for (int i = 0; i < need; i++) if (!(partHave >> i & 1)) { miss = i; k++; }
    if (k == 1 && partHave >> CLEAR_PACKETS & 1) { uint8_t* x = part[miss]; memcpy(x, part[CLEAR_PACKETS], sizeof part[0]); for (int i = 0; i < need; i++) if (i != miss) for (size_t j = 0; j < sizeof part[0]; j++) x[j] ^= part[i][j]; partHave |= 1 << miss; int m = total - miss * CLEAR_FRAMES; if (m > CLEAR_FRAMES) m = CLEAR_FRAMES; hearFrames(CLEARQ, base + miss * CLEAR_FRAMES * 3, x, m); }
    endAt = base + total * 3;
  }
  if (fl & 4) { gotEnd = true; if (!clear || (fl & 8)) hearStop(now); }
}
void Node::hearStop(uint32_t now) {            // tell them twice how much of it came through
  if (!talkFrom) return; ended = gotEnd; uint32_t all = endAt; tellTo = talkFrom; tellId = hearId; tellPct = !gotEnd ? 0 : all ? (hadUnits * 100 / all > 100 ? 100 : hadUnits * 100 / all) : 100; if (!gotEnd && hadUnits) tellPct = 50; tellAgain = 3; tellAt = now; hurry = true;
  if (tellWant != 1 || tellPct < 85) tellWant = 0; lastHearFrom = talkFrom; lastHearId = hearId; lastHearAt = now; talkFrom = 0; ear = false; fastUntil = now + 20000; hal.hearEnd(); touch(false);
}
void Node::talkGot(const uint8_t* b) {
  if (b[0] != talkId) return; uint32_t now = t(); reportAt = now; wantClear = b[1] == 1; wantAt = now; wantFrom = talkTo;
  if (talking == CHECKING && b[3]) { fastUntil = now + 20000; if (b[2] < 60 && keepable) toClip(); else { talking = SILENT; talkEnd = b[2] < 60 ? TOO_FAR : HEARD; } touch(false); }
}
void Node::talkLoop(uint32_t now) {
  if (expectAt && now - expectAt > 9000) { expectAt = 0; if (!talkFrom && talking == SILENT) fastOn = false; }        // they called, but none of it reaches us
  if (talking == LIVE && wantClear && now - reportAt > 17000) { wantClear = false; touch(false); }                     // no word from them: better the sound that reaches further
  if (talking == CHECKING && past(now, talkAt)) { if (keepable) toClip(); else { talking = SILENT; talkEnd = TOO_FAR; touch(false); } }
  if (!talkFrom) return;
  if (now - heardTalk > (gotEnd ? 600u : 10000u)) { hearStop(now); return; }
  if (ear && tellWant == 1 && now - heardTalk > 1700) { tellWant = 0; noClearUntil = now + 20000; tellTo = talkFrom; tellId = hearId; tellPct = 0; tellAgain = 0; tellAt = toldAt = now; hurry = true; gotUnits = hadUnits; hadAt = endAt; }     // the clear sound stopped coming: ask for the other one at once
  if (now - heardTalk > 5500 && now - flipAt > (flipAt == heardTalk ? 5500u : 1500u) && (ear || (tellClearAt && now - tellClearAt < 120000))) { ear = !ear; flipAt = now; }      // lost them: try the other kind
  if (now - toldAt > 4000 && !tellTo && !gotEnd) {
    int span = (uint16_t)(endAt - hadAt), pct = span > 0 ? (int)(hadUnits - gotUnits) * 100 / span : 0; toldAt = now; hadAt = endAt; gotUnits = hadUnits; if (pct > 100) pct = 100;
    bool now_ = tellWant == 1; if (pct < 85 || talkRssi < -108) { if (now_ && span > 0) noClearUntil = now + 20000; now_ = false; } else if (talkRssi >= -102 && past(now, noClearUntil)) now_ = true;
    tellTo = talkFrom; tellId = hearId; tellPct = pct; tellWant = now_; if (now_) tellClearAt = now; tellAgain = 0; tellAt = now;
  }
}

// ---------------------------------------------------------------- mesh
// Contents of a MESH packet: type and hops so far 1 | who sent this copy 3 | who should pass it on 3 (ANYONE = everyone) | the carried contents.
// The header names the first sender and the last receiver, so nothing changes on the way but these seven bytes.
static constexpr size_t MESH_HEAD = HEAD + 7;
size_t Node::meshHead(uint8_t* o, Type ty, uint8_t hops, uint32_t to, uint32_t from, uint16_t dev, uint16_t s, uint32_t next) {
  head(o, MESH, to, s); p24(o + 6, from); p16(o + 9, dev); o[HEAD] = ty << 4 | hops; p24(o + HEAD + 1, number); p24(o + HEAD + 4, next); return MESH_HEAD;
}
void Node::heardFrom(uint32_t n, int rssi, uint8_t ch, bool night) {
  Near* x = nearOf(n); uint32_t now = t();
  if (!night && (!x || now - x->at > 600000)) for (Out& o : out) if (o.used && o.to != n && o.to != ANYONE && o.tries > 2) { Contact* c = find(o.to); if (c && c->heard && now - c->heardAt < 120000) continue; o.at = now + 500 + hal.rnd() % 3000; o.tries = 1; o.called = false; }     // someone new who may pass on what is waiting
  if (!x) { x = nears; for (Near& y : nears) if (!y.number) { x = &y; break; } else if (now - y.at > now - x->at) x = &y; *x = Near(); x->number = n; x->rssi = rssi; }
  x->rssi = (x->rssi + rssi) / 2; x->at = now; x->asleep = night; x->calls = x->missed = 0; if (ch < WAKE_CHANNELS) x->wakeCh = ch;
  if (night) return;                                                           // someone we called is awake: go on at once
  for (Out& o : out) if (o.used && o.mesh && o.called && o.next == n) o.at = now + 100; for (Pass& q : pass) if (q.used && q.called && q.next == n) q.at = now + 100;
}
void Node::learn(uint32_t dest, uint32_t via, uint8_t hops) {
  if (dest == number || !dest || dest > NUMBER_MAX) return; uint32_t now = t(); Path* x = nullptr; for (Path& r : paths) if (r.dest == dest) x = &r;
  if (x && x->via != via && x->hops < hops && now - x->at < 60000) return;       // the shorter one, unless it is old
  if (!x) { x = paths; for (Path& r : paths) if (!r.dest) { x = &r; break; } else if (now - r.at > now - x->at) x = &r; }
  x->dest = dest; x->via = via; x->hops = hops; x->at = now;
}
bool Node::company(uint32_t except, uint32_t within) { for (Near& x : nears) if (x.number && x.number != except && t() - x.at < within) return true; return false; }
bool Node::mustCall(uint32_t n) { Near* x = n == ANYONE ? nullptr : nearOf(n); return x && (x->asleep || t() - x->at > 170000); }
void Node::silent(uint32_t n) { Near* x = n == ANYONE ? nullptr : nearOf(n); if (!x || ++x->missed < 2) return; x->missed = 2; for (Path& r : paths) if (r.via == n) r = Path(); }     // twice: forget the paths through them
size_t Node::callNear(uint8_t* o, uint32_t n) {
  Near* x = nearOf(n); callCh = x && x->wakeCh < WAKE_CHANNELS && x->calls % 3 == 0 ? x->wakeCh : homeChannel(n); if (x) x->calls++; mode = M_CALL; sentPackets++; return head(o, WAKE, n, seq++);
}
uint8_t Node::modeTo(uint32_t n, int tries) { Near* x = n == ANYONE ? nullptr : nearOf(n); return x && t() - x->at < 120000 && x->rssi > -112 && tries % 3 != 2 ? M_FAR : M_LONG; }
uint32_t Node::nextHop(uint32_t dest, uint32_t not1, uint32_t not2, int tries, bool& known) {
  uint32_t now = t(); known = true; Near* d = nearOf(dest); if (d && not1 && now - d->at < 600000 && d->missed < 2) return dest;       // we hear them ourselves
  if (tries % 3 != 2) for (Path& r : paths) if (r.dest == dest && now - r.at < 900000 && r.via != not1 && r.via != not2 && nearOf(r.via) && nearOf(r.via)->missed < 2) return r.via;
  known = false; bool awake = false; for (Near& x : nears) awake |= x.number && x.missed < 2 && x.number != not1 && x.number != not2 && x.number != dest && !x.asleep && now - x.at < 170000; if (awake) return ANYONE;
  Near* a[24]; int k = 0; for (Near& x : nears) if (x.number && x.number != not1 && x.number != not2 && x.number != dest && now - x.at < 6 * 3600000u) a[k++] = &x;      // all asleep: call them one by one
  if (!k) return ANYONE; known = true; return a[turn++ % k]->number;
}
Node::Seen* Node::seenId(uint32_t from, uint32_t to, uint16_t s, uint8_t ty, bool make) {
  for (Seen& x : seenM) if (x.from == from && x.seq == s && x.type == ty && x.to == to) return &x; if (!make) return nullptr;
  Seen& x = seenM[seenMN]; seenMN = (seenMN + 1) & 31; x = Seen(); x.from = from; x.to = to; x.seq = s; x.type = ty; x.at = t(); return &x;
}
// An answer was heard: what "from" sent to "to" has arrived. Nobody has to carry it any further.
void Node::arrivedAt(uint32_t from, uint32_t to, uint16_t s) {
  for (Seen& x : seenM) if (x.from == from && x.to == to && x.seq == s && x.type != ACK) x.done = true;
  for (Pass& x : pass) if (x.used && x.from == from && x.to == to && x.seq == s) x.used = false;
}
void Node::sendBack(uint32_t to, uint32_t from, uint16_t s, uint8_t hops, uint8_t how) {
  bool known; uint32_t next = direct(to, 600000) ? to : nextHop(to, from, 0, 0, known); if (nBack == 8 || hops > MAX_HOPS) return;
  for (int i = 0; i < nBack; i++) if (back[i].to == to && back[i].from == from && back[i].seq == s) return; back[nBack++] = {to, from, next, s, hops, how == M_FAST ? (uint8_t)M_FAR : how};
}
void Node::meshIn(const uint8_t* p, size_t n, int rssi, uint8_t how) {
  if (n < MESH_HEAD) return; Type ty = Type(p[HEAD] >> 4); uint8_t hops = p[HEAD] & 15; uint32_t to = g24(p + 3), from = g24(p + 6), by = g24(p + HEAD + 1), next = g24(p + HEAD + 4), now = t(); uint16_t dev = g16(p + 9), s = g16(p + 11);
  if (!from || from > NUMBER_MAX || !by || by > NUMBER_MAX || by == number || hops > MAX_HOPS) return; const uint8_t* b = p + MESH_HEAD; size_t l = n - MESH_HEAD;
  if (ty != TEXT && ty != ACK && ty != REQUEST && ty != ACCEPT && ty != REMOVE && ty != STOP && ty != POSITION) return; if (l > (size_t)TEXT_LEN) return;
  heardFrom(by, rssi, p[13], false);
  if (from == number && dev == device && ty != ACK) {                         // our own, passed on by someone: now it needs time to reach the end
    if (ty != POSITION) { uint8_t far = 3; for (Path& r : paths) if (r.dest == to) far = r.hops + 1; for (Out& o : out) if (o.used && o.to == to && o.seq == s) { o.carried = true; uint32_t w = now + 14000 + 9000u * far + hal.rnd() % 5000; if ((int32_t)(w - o.at) > 0) o.at = w; if (lastOut == &o - out) lastWait = w - now; } }
    return;
  }
  if (from != by) learn(from, by, hops);
  if (ty == ACK) {
    arrivedAt(to, from, s); if (to != number && ((next != number && next != ANYONE) || !relay)) return;
    if (to != number) { Seen* e = seenId(from, to, s, ACK, true); if (e->passedAt && now - e->passedAt < 8000) return; e->passedAt = now | 1; sendBack(to, from, s, hops + 1, how); return; }
  }
  bool forMe = to == number; if (ty == POSITION) for (size_t i = 10; i + 3 <= l; i += 3) forMe |= g24(b + i) == number;
  Seen* e = ty == ACK ? nullptr : seenId(from, to, s, ty, false); bool fresh = !e; if (ty != ACK && !e) e = seenId(from, to, s, ty, true);
  if (forMe && !(ty == POSITION && !fresh)) {                                 // for us: open it as if it had come directly
    uint8_t q[HEAD + TEXT_LEN]; memcpy(q, p, HEAD); q[2] = VERSION << 4 | ty; memcpy(q + HEAD, b, l); if (from == by) q[13] = p[13]; else q[13] = 255;
    viaNow = from == by ? 0 : by; hopsNow = hops; received(q, HEAD + l, rssi, how); viaNow = 0;
  }
  if (to == number || !relay || !ready() || hops + 1 > MAX_HOPS) return;
  if (e->done) { if (ty != POSITION && (next == number || next == ANYONE)) sendBack(from, to, s, 1, how); return; }     // we know that it arrived: tell them again
  bool mine = next == number;
  for (Pass& x : pass) if (x.used && x.from == from && x.to == to && x.seq == s && x.type == ty) {
    if (hops > x.hops) {                                                      // somebody else has passed it on
      if (ty == POSITION ? ++x.others >= 2 : x.next != ANYONE && by == x.next) { x.used = false; return; }
      if (ty != POSITION) { x.at = now + 28000 + hal.rnd() % 12000; if (++x.others > 3) x.used = false; }       // step in later if no answer comes past
      if (lastPass == &x - pass) lastWait = x.at - now;
    } else if (mine && !x.tries) x.at = now + 200;
    return;
  }
  if (ty == POSITION) { if (!fresh) return; bool needed = false; for (size_t i = 10; i + 3 <= l; i += 3) needed |= g24(b + i) != number && g24(b + i) != by; if (!needed) return; for (Pass& x : pass) if (x.used && x.type == POSITION && x.from == from) x.used = false; }
  else if (!mine && next != ANYONE) return;
  if (e->passedAt && now - e->passedAt < 15000) return;                       // done a moment ago
  Pass* x = nullptr; for (Pass& q : pass) if (!q.used) x = &q; if (!x) for (Pass& q : pass) if (q.type == POSITION) x = &q; if (!x) return;
  x->used = true; x->called = false; x->type = ty; x->from = from; x->to = to; x->before = by; x->next = ANYONE; x->dev = dev; x->seq = s; x->hops = hops + 1; x->tries = x->others = 0; x->how = how; x->n = l; memcpy(x->d, b, l);
  bool known; if (ty != POSITION) x->next = nextHop(to, by, from, 0, known); else known = false;
  // The one who was asked goes first. Otherwise those with a known path, then those far from the last sender, because they reach furthest
  x->at = now + (mine ? 200 : (how == M_LONG ? 3000u : 700u) * (hal.rnd() % 3 + (known ? 0 : 1) + (rssi > -95 ? 1 : 0)) + hal.rnd() % 400);
}
size_t Node::passPacket(uint8_t* o, Pass& x, uint32_t now) {
  if (Seen* e = seenId(x.from, x.to, x.seq, x.type, true)) { if (e->done) { x.used = false; return 0; } e->passedAt = now | 1; }
  if (!x.called && x.tries && !x.others) silent(x.next);
  bool known = false; if (!x.called) x.next = x.type == POSITION ? ANYONE : nextHop(x.to, x.before, x.from, x.tries, known);
  if (!x.called && mustCall(x.next)) { x.called = true; x.at = now + 9000; lastPass = &x - pass; lastWait = 6500; return callNear(o, x.next); }
  known = x.next != ANYONE; x.called = false; size_t n = meshHead(o, x.type, x.hops, x.to, x.from, x.dev, x.seq, x.next); memcpy(o + n, x.d, x.n); n += x.n;
  mode = x.type == POSITION ? x.how : modeTo(x.next, x.tries); twice = x.type != POSITION && mode == M_LONG && n <= (size_t)MAX_TWICE; answer = x.type != POSITION; x.tries++; sentPackets++; passedOn++;
  if (x.type == POSITION || x.tries >= 3) { x.used = false; return n; }
  uint32_t w = (mode == M_LONG ? 5500 + 33 * (uint32_t)n : 1500) + (known ? 6000 : 15000) + hal.rnd() % 4000; x.at = now + w; lastPass = &x - pass; lastWait = w; return n;
}

// Standby
// A call after a burst on the spare channel hops over fixed channels. The agreed one is never among them, so one blocked channel cannot stop both ways in.
void Node::newWakeChannel() { uint8_t h = homeChannel(number); bool bad; do { wakeCh = hal.rnd() % WAKE_CHANNELS; bad = wakeCh == h; for (int k = 0; k < 5; k++) bad |= wakeCh == (h + 25 + 7 * k) % WAKE_CHANNELS; } while (bad); }
bool Node::restful(uint32_t after) {
  uint32_t now = t(); bool busy = talking != SILENT || talkFrom || nAck || nBack || relay == 2 || sharingWith() || fastOn || gotFor || clipState == CALLING || clipState == SENDING_FAST || clipState == SENDING_FAR;
  for (Out& o : out) if (o.used && (int32_t)(o.at - now) < 15000) busy = true;
  for (Pass& x : pass) busy |= x.used;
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
  uint32_t now = t(); if (strangerAt && now - strangerAt < (relay && nearOf(g24(p + 6)) ? 30000u : 600000u)) return false; strangerAt = now; return true;   // someone new, at most every 10 minutes
}

// Saved state: a small header, contacts, then messages. Kept field by field so later versions can still read it.
struct SavedContact { uint32_t number; uint16_t device; uint8_t state, renamed, unread; char name[NAME_LEN + 1]; };
struct SavedHead { uint32_t magic, number; uint16_t nC, nM; char name[NAME_LEN + 1]; uint8_t visible; };
static constexpr uint32_t MAGIC = 0x317A4D53;
void Node::store() {
  dirty = false; size_t sz = sizeof(SavedHead) + nContacts * sizeof(SavedContact) + nMessages * sizeof(Message);
  uint8_t* buf = (uint8_t*)calloc(1, sz); if (!buf) return;
  SavedHead* h = (SavedHead*)buf; h->magic = MAGIC; h->number = number; h->nC = nContacts; h->nM = nMessages; memcpy(h->name, name, sizeof name); h->visible = visible | relay << 1 | 8 | rightHand << 4 | clipMode << 5 | volume << 6;
  uint8_t* q = buf + sizeof *h;
  for (int i = 0; i < nContacts; i++, q += sizeof(SavedContact)) { SavedContact s; memset(&s, 0, sizeof s); Contact& c = contacts[i]; s.number = c.number; s.device = c.device; s.state = c.state; s.renamed = c.renamed; s.unread = c.unread; memcpy(s.name, c.name, sizeof s.name); memcpy(q, &s, sizeof s); }
  memcpy(q, messages, nMessages * sizeof(Message)); hal.save(buf, sz); free(buf);
}
void Node::restore() {
  size_t max = sizeof(SavedHead) + MAX_CONTACTS * sizeof(SavedContact) + MAX_MESSAGES * sizeof(Message); uint8_t* buf = (uint8_t*)malloc(max); if (!buf) return;
  size_t n = hal.load(buf, max); SavedHead h; if (n >= sizeof h) memcpy(&h, buf, sizeof h);
  if (n >= sizeof h && h.magic == MAGIC && h.nC <= MAX_CONTACTS && h.nM <= MAX_MESSAGES && n == sizeof h + h.nC * sizeof(SavedContact) + h.nM * sizeof(Message)) {
    number = h.number; memcpy(name, h.name, sizeof name); name[NAME_LEN] = 0; visible = h.visible & 1; relay = h.visible & 8 ? h.visible >> 1 & 3 : 1; if (relay > 2) relay = 1; rightHand = h.visible & 16; clipMode = h.visible >> 5 & 1; volume = (h.visible >> 6) % 3; nContacts = h.nC; nMessages = h.nM; uint8_t* q = buf + sizeof h;
    for (int i = 0; i < nContacts; i++, q += sizeof(SavedContact)) { SavedContact s; memcpy(&s, q, sizeof s); Contact& c = contacts[i]; c = Contact(); c.number = s.number; c.device = s.device; c.state = Friend(s.state); c.renamed = s.renamed; c.unread = s.unread; memcpy(c.name, s.name, sizeof c.name); c.name[NAME_LEN] = 0; }
    memcpy(messages, q, nMessages * sizeof(Message));
  }
  free(buf);
}
}  // namespace msg
