#include "squeeze.h"
#include "node.h"
#include "secret.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

namespace msg {
// Packet: 'M' 'z' | version+type | to 3 | from 3 | device 2 | seq 2 | wake channel 1 = 14 bytes, then the contents. In sealed packets "device" is the upper half of
// the packet's number, of which seq is the lower. Here in Node people always have their numbers; seal.cpp puts the labels on. Strangers are known by label alone.
static constexpr size_t HEAD = 14;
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
  bool had = seqLimit; seq = had ? seqLimit : 1 + hal.rnd() % 60000; seqLimit = seq + 4096; if (had) store();      // a restart never uses a packet number again
  // anything that had not arrived before the restart goes out again
  for (int i = 0; i < nContacts; i++) if (contacts[i].state == ASKED) queue(REQUEST, contacts[i].number); else if (contacts[i].state == FRIENDS && !contacts[i].k.ready) queue(ACCEPT, contacts[i].number); else if (contacts[i].state == FRIENDS && !(contacts[i].k.knowsMe && contacts[i].k.tagged)) queue(KEY, contacts[i].number);
  for (int i = 0; i < nMessages; i++) if (messages[i].state == WAITING) queue(TEXT, messages[i].number, messages[i].seq);      // under its old number: if it did arrive and only the tick got lost, they recognise it
}
void Node::setName(const char* s) { if (strncmp(name, s, NAME_LEN)) for (int i = 0; i < nContacts; i++) if (contacts[i].k.ready && contacts[i].state == FRIENDS) queue(KEY, contacts[i].number); copy(name, s, NAME_LEN); helloAt = t() + 300; touch(); }
void Node::newNumber() { do number = 1000000 + hal.rnd() % (NUMBER_MAX - 1000000 + 1); while (find(number)); random(tag, 16); mine.ok = false; numberClash = picked = false; askLeft = 0; helloAt = t() + 500; touch(); }
bool Node::pickNumber(uint32_t n) {
  if (nContacts || !goodNumber(n)) return false; number = n; random(tag, 16); mine.ok = false; numberClash = false; picked = true; askLeft = 12; askNext = t() + 300; helloAt = t() + 4000; touch(); return true;
}
Contact* Node::find(uint32_t n) { for (int i = 0; i < nContacts; i++) if (contacts[i].number == n) return &contacts[i]; return nullptr; }
Contact* Node::make(uint32_t n) {
  if (Contact* c = find(n)) return c;
  if (nContacts == MAX_CONTACTS) return nullptr;
  Contact& c = contacts[nContacts++]; c = Contact(); c.number = c.real = n; return &c;
}
Contact* Node::add(uint32_t n, const char* called) {
  if (!goodNumber(n) || n == number) return nullptr;
  Contact* c = findReal(n); if (!c) c = make(n); if (!c) return nullptr; const uint32_t real = n; n = c->number;
  if (called && *called) { copy(c->name, called, NAME_LEN); c->renamed = true; }
  if (!c->name[0]) for (int i = 0; i < nNearby; i++) if (nearby[i].number == real) copy(c->name, nearby[i].name, NAME_LEN);
  if (c->state == ASKS_ME) accept(n);         // they already asked you
  else if (c->state != FRIENDS) { if (c->state != ASKED) newKeys(*c); c->state = ASKED; queue(REQUEST, n); }
  touch(); return c;
}
bool Node::accept(uint32_t n) { Contact* c = find(n); if (!c || c->state != ASKS_ME) return false; { uint8_t f[16]; bool had = c->k.printed; memcpy(f, c->k.print, 16); newKeys(*c); memcpy(c->k.print, f, 16); c->k.printed = had; } c->state = FRIENDS; queue(ACCEPT, n); touch(); return true; }
void Node::remove(uint32_t n) {
  Contact* c = find(n); if (!c) return;
  drop(REQUEST, n); drop(ACCEPT, n); drop(TEXT, n); drop(STOP, n); drop(KEY, n); queue(REMOVE, n); bool shared = c->sharing; if (c->k.ready) { for (int j = 0; j < 6; j++) if (gone[j].number == n) goneN = j; gone[goneN].number = n; gone[goneN].real = c->real; gone[goneN].k = c->k; goneN = (goneN + 1) % 6; }
  int i = c - contacts; for (; i < nContacts - 1; i++) contacts[i] = contacts[i + 1]; nContacts--;
  int k = 0; for (int j = 0; j < nMessages; j++) if (messages[j].number != n) { if (k != j) messages[k] = messages[j]; k++; } nMessages = k;
  if (shared && sharingWith()) newPosKey(); touch();
}
void Node::rename(uint32_t n, const char* s) { Contact* c = find(n); if (!c || !*s) return; copy(c->name, s, NAME_LEN); c->renamed = true; touch(); }
void Node::forget(int i) {
  if (i < 0 || i >= nMessages) return; Message& m = messages[i]; if (m.state == WAITING) for (Out& o : out) if (o.used && o.type == TEXT && o.to == m.number && o.seq == m.seq) { if (lastOut == &o - out) lastOut = -1; o.used = false; }
  memmove(&messages[i], &messages[i + 1], (nMessages - i - 1) * sizeof(Message)); nMessages--; touch();
}
void Node::addMessage(uint32_t n, uint16_t s, Sent st, const char* txt) {
  if (nMessages == MAX_MESSAGES) {            // forget the oldest one that is not still waiting
    int k = 0; while (k < nMessages - 1 && messages[k].state == WAITING) k++;
    if (messages[k].state == WAITING) for (Out& o : out) if (o.used && o.type == TEXT && o.seq == messages[k].seq) o.used = false;
    memmove(&messages[k], &messages[k + 1], (nMessages - k - 1) * sizeof(Message)); nMessages--;
  }
  Message& m = messages[nMessages++]; m.number = n; m.seq = s; m.state = st; m.epoch = hal.epoch(); copy(m.text, txt, TEXT_LEN); touch(); if (st == INCOMING) dirtyAt = hal.ms() - 1501;      // saved before the tick has left, so a power cut cannot lose a text that the sender believes is here
}
bool Node::sendText(uint32_t n, const char* s) {
  Contact* c = find(n); if (!c || c->state != FRIENDS || !s[strspn(s, " ")]) return false;      // a text of only spaces is a slip of the finger
  uint16_t q = next(); addMessage(n, q, WAITING, s); queue(TEXT, n, q); return true;
}
bool Node::share(uint32_t n, uint32_t sec) {
  Contact* c = find(n); if (!c || c->state != FRIENDS) return false;
  if (!c->sharing && sharingWith() >= MAX_SHARE) return false;
  bool was = c->sharing, first = !sharingWith(); c->sharing = true; shareAt = t(); if (first) newPosKey(); else if (!was) wrapFast = sharingWith(); c->shareUntil = sec ? t() + sec * 1000 : 0; if (sec && !c->shareUntil) c->shareUntil = 1;
  drop(STOP, n); posAtMs = 0; touch(false); return true;
}
void Node::stopSharing(uint32_t n) { Contact* c = find(n); if (!c || !c->sharing) return; c->sharing = false; queue(STOP, n); if (sharingWith()) newPosKey(); touch(false); }      // the others get a new key, so this one cannot read on
int Node::sharingWith() const { int k = 0; for (int i = 0; i < nContacts; i++) k += contacts[i].sharing; return k; }
void Node::markRead(uint32_t n) { Contact* c = find(n); if (c && c->unread) { c->unread = 0; touch(); } }
void Node::lookNearby() { nNearby = 0; searches++; queue(WHO, ANYONE); touch(false); }

void Node::queue(Type ty, uint32_t to, uint16_t s) {
  if (ty != TEXT) for (Out& o : out) if (o.used && o.type == ty && o.to == to) { o.tries = 0; o.called = o.mesh = false; o.at = t(); if (ty == KEY || ty == ACCEPT) { o.seq = next(); o.wTo = 0; } return; }
  for (Out& o : out) if (!o.used) { o.used = true; o.mesh = o.carried = false; o.next = 0; o.type = ty; o.to = to; o.seq = s ? s : next(); o.wTo = 0; o.tries = 0; o.called = false; o.at = t(); return; }
  // full: a waiting text stays marked as waiting and loop() queues it when there is room
}
void Node::drop(Type ty, uint32_t to) { for (Out& o : out) if (o.used && o.type == ty && o.to == to) o.used = false; }
bool Node::duplicate(uint32_t f, uint32_t s) {
  for (int i = 0; i < 128; i++) if (seenFrom[i] == f && seenSeq[i] == s) return true;
  seenFrom[seenN] = f; seenSeq[seenN] = s; seenN = (seenN + 1) & 127; return false;
}

void Node::loop() {
  if (hal.radioTime() / 86400 != wakeDay) newWakeChannel();
  uint32_t now = t();
  for (int i = 0; i < nContacts; i++) {
    Contact& c = contacts[i];
    if (c.sharing && c.shareUntil && past(now, c.shareUntil)) stopSharing(c.number);
    if (c.live && now - c.posAt > (c.hops ? 480000u : 180000u)) { c.live = false; touch(false); }
    uint32_t* times[] = {&c.posAt, &c.heardAt, &c.meshAt}; for (uint32_t* at : times) if (*at && now - *at > 1728000000u) *at = (now - 1728000000u) | 1;      // 20 days ago at most: the milliseconds start over after 49 days, and then an old position would look new
  }
  for (int i = 0; i < nMessages; i++) if (messages[i].state == WAITING) {
    bool q = false; for (Out& o : out) q |= o.used && o.type == TEXT && o.seq == messages[i].seq && o.to == messages[i].number;
    if (!q) { queue(TEXT, messages[i].number, messages[i].seq); break; }
  }
  talkLoop(now);
  if (dirty && now - dirtyAt > 1500) store();
}

size_t Node::head(uint8_t* o, Type ty, uint32_t to, uint16_t s) {
  o[0] = 'M'; o[1] = 'z'; o[2] = PLAIN << 4 | (ty == KEY ? HELLO : ty); p24(o + 3, to); p24(o + 6, number); p16(o + 9, device); p16(o + 11, s); o[13] = wakeCh; return HEAD;
}
// Voice. One side calls (far mode), the other answers, then both use the fast mode until 20 s after the last clip.
// The clip goes out in parts; the receiver lists which ones it has, and only the missing ones are sent again.
bool Node::voiceMode() { if (fastOn && past(t(), fastUntil)) fastOn = false; return fastOn; }
bool Node::sendClip(uint32_t n, const uint8_t* p, size_t len) {
  Contact* c = find(n); if (!c || c->state != FRIENDS || !c->k.ready || !len || len > (size_t)MAX_CLIP || clipState == CALLING || clipState == SENDING_FAST || clipState == SENDING_FAR) return false;
  if (p != clipOut) memcpy(clipOut, p, len); clipN = len; clipId = next(); int k = (len + CLIP_PART - 1) / CLIP_PART; left = k == 32 ? 0xFFFFFFFF : (1u << k) - 1; startRound(); rounds = callTries = rang = 0; clipAt = t(); 
  if (fastOn && (int32_t)(fastUntil - t()) < 5000) fastOn = false;
  if (noFastTo == n && !past(t(), noFastUntil)) clipState = SENDING_FAR; else clipState = voiceMode() && clipTo == n ? SENDING_FAST : CALLING;
  if (clipState == SENDING_FAST) fastUntil = t() + 45000;
  gotAny = false; clipTo = n; touch(false); return true;
}
size_t Node::clipPacket(uint8_t* o, uint32_t now) {
  if (clipState != CALLING && clipState != SENDING_FAST && clipState != SENDING_FAR) return 0;
  if (clipState == SENDING_FAST && !voiceMode()) { clipState = SENDING_FAR; rounds = 0; startRound(); clipAt = now + 1000; touch(false); }
  if (!past(now, clipAt)) return 0;
  if (clipState == CALLING && callFirst(find(clipTo), now)) { callTries++; clipAt = now + 9000; return head(o, WAKE, clipTo, next()); }
  if (clipState == CALLING) {
    if (callTries >= 6) { clipState = SENDING_FAR; startRound(); touch(false); return 0; }
    callTries++; rang++; clipAt = now + 3000 + hal.rnd() % 1000; mode = pick(find(clipTo), callTries - 1); answer = true; return head(o, VOICE_ON, clipTo, clipId);
  }
  if (!round) {                               // no list came back
    if (++rounds >= (clipState == SENDING_FAST ? (gotAny ? 7 : 4) : 16)) { if (clipState == SENDING_FAST) { fastOn = false; noFastTo = clipTo; noFastUntil = now + 300000; return 0; } clipState = FAILED; touch(false); return 0; }
    round = left & (0 - left);                // ask again with one missing part
  }
  int i = 0; while (!(round >> i & 1)) i++;
  round &= ~(1u << i); int k = (clipN + CLIP_PART - 1) / CLIP_PART; size_t l = i == k - 1 ? clipN - i * CLIP_PART : CLIP_PART, n = head(o, VOICE, clipTo, next());
  p16(o + n, clipId); o[n + 2] = i | (round ? 0 : 0x80); o[n + 3] = k; memcpy(o + n + 4, clipOut + i * CLIP_PART, l); bool quick = clipState == SENDING_FAST; mode = quick ? M_FAST : M_FAR;
  if (!round) { clipWait = quick ? 2600 : 9000; clipAt = now + 60000; } else if (!quick) { clipWait = 700; clipAt = now + 60000; }      // leave a moment in which they can ask for a repair   // the wait starts when this part has left
  return n + 4 + l;
}
// Clearly strong a moment ago: the quicker FAR mode, with every sixth try in LONG. Otherwise LONG.
bool Node::near(const Contact* c) { return c && c->heard && t() - c->heardAt < 120000 && c->rssi > -112; }
uint8_t Node::pick(const Contact* c, int tries) { if (near(c)) return tries % 6 == 5 || (tries % 6 == 3 && c->rssi < -95) ? M_LONG : M_FAR; return !tries && c && c->heard && t() - c->heardAt < 1800000 && c->rssi > -112 ? M_FAR : M_LONG; }      // close by half an hour ago: one quick try first. Not so strong a moment ago: they may have walked out of reach, so LONG gets more turns
void Node::met() { if (metAt && t() - metAt < 45000) return; metAt = mark(t()); if (visible) { helloAt = t() + 500 + hal.rnd() % 2500; broadcasts &= 0xFE; }      // someone new to our rhythm: say hello, then friends know that we are awake and need no wake-up call first
  for (Out& o : out) if (o.used && (o.tries > 1 || o.called) && &o - out != lastOut && (int32_t)(o.at - t()) > 4000) { o.at = t() + 3000 + hal.rnd() % 1500; o.called = false; if (o.tries > 6) o.tries = 6; } }
void Node::beingRepaired() {
  if (clipState == SENDING_FAR && lastOut < 0) { uint32_t w = t() + 2500; if ((int32_t)(w - clipAt) > 0) clipAt = w; }      // a part of a voice message: the next one waits until it is whole
  int i = lastOut >= 0 ? lastOut : lastTry; if (i < 0 || !out[i].used) return; uint32_t w = t() + 11000; if (lastOut >= 0) { if (lastWait < 11000) lastWait = 11000; } else if ((int32_t)(w - out[i].at) > 0) out[i].at = w; }
size_t Node::nextReply(uint8_t* o) { answer = false; return wire(o, makeReply(o)); }
size_t Node::nextPacket(uint8_t* o) { wiring = nullptr; return wire(o, makePacket(o)); }
size_t Node::makeReply(uint8_t* o) {
  mode = M_FAR; if (!ready()) return 0;
  size_t n; if (enterFast == 2) { enterFast = 0; fastOn = true; fastUntil = t() + 45000; }   // our answer to a voice call has left, now we may switch
  bool fastFirst = fastOn && (gotFor || (tellTo && past(t(), tellAt)));       // these go in the fast seconds, a tick may have to wait for the shared one
  if (nAck && !fastFirst) {
    Ack a = ack[0]; if (enterFast == 1 && a.voice) enterFast = 2;
    nAck--; memmove(ack, ack + 1, nAck * sizeof(Ack)); replySealed = a.sealed; replyDev = a.dev; replyTo = a.wTo; replyFrom = a.wFrom; mode = a.mode; sentPackets++;
    return a.via ? meshHead(o, ACK, 0, a.to, a.seq, a.via) : head(o, ACK, a.to, a.seq);
  }
  if (nBack && !fastOn) { Back b = back[0]; nBack--; memmove(back, back + 1, nBack * sizeof(Back)); mode = b.how; sentPackets++; passedOn++; n = rawMesh(o, b.sealed, ACK, b.hops, b.wTo, b.wFrom, b.dev, b.seq, b.next); return n; }
  if (tellTo && past(t(), tellAt)) {          // how well we hear them
    size_t n = head(o, VOICE_GOT, tellTo, next()); o[n] = tellId; o[n + 1] = tellWant; o[n + 2] = tellPct; o[n + 3] = tellAgain ? 1 : 0; mode = tellAgain ? M_FAST : M_FAR; if (tellAgain && --tellAgain) tellAt = t() + 1300; else tellTo = 0; return n + 4;
  }
  if (gotFor) {                               // tell the sender which parts we have
    size_t n = head(o, VOICE_GOT, gotFor, next()); p16(o + n, gotId); p32(o + n + 2, gotMap); gotFor = 0; mode = voiceMode() ? M_FAST : M_FAR; return n + 6;
  }
  return 0;
}
// POSITION contents: which key 1 | for how many 1 | for whom, 3 each | who of them gets the key now, one bit each 1 | the key, sealed for each of those 16 |
// sealed with that key: position 10, whose positions we can read ourselves, one bit each 1. From that bit everyone knows who still needs the key.
static constexpr size_t POS_REST = POS_LEN + TAG;
size_t Node::whereAmI(uint8_t* o, size_t n, uint16_t s) {
  Contact* who[MAX_SHARE]; int k = 0, need = 0; for (int i = 0; i < nContacts && k < MAX_SHARE; i++) if (contacts[i].sharing && contacts[i].k.tagged) { need += !contacts[i].hasMine; who[k++] = &contacts[i]; }
  int w = wrapFast > 0 ? (o[2] & 15) == MESH ? 2 : 4 : need > 2 || ++wrapTurn & 1 ? 1 : 0; if (w > need) w = need; wrapFast -= w; if (!w) wrapFast = 0; uint8_t gets = 0, can = 0;
  o[n++] = posKeyId; o[n++] = k; for (int i = 0; i < k; i++, n += 3) { p24(o + n, toWire(who[i]->number)); can |= (who[i]->posKeyId && who[i]->posKeyId == who[i]->posKeySeen) << i; }
  while (w) { wrapNext = (wrapNext + 1) % k; if (!who[wrapNext]->hasMine && !(gets >> wrapNext & 1)) { gets |= 1 << wrapNext; w--; } }
  o[n++] = gets; for (int i = 0; i < k; i++) if (gets >> i & 1) { wrap(o + n, posKey, number, who[i]->number, full(s)); n += 16; }
  p32(o + n, fix.lat); p32(o + n + 4, fix.lon); o[n + 8] = fix.kmh; o[n + 9] = fix.battery; o[n + 10] = can; return n + POS_LEN;
}
static int bits(uint8_t v) { int k = 0; for (; v; v &= v - 1) k++; return k; }
static int listed(const uint8_t* b, size_t l) { if (l < 3 + POS_REST) return 0; int k = b[1]; return k > MAX_SHARE || l < 3 + 3u * k + POS_REST || b[2 + 3 * k] >> k || l != 3 + 3u * k + 16u * bits(b[2 + 3 * k]) + POS_REST ? 0 : k; }      // how many names follow, 0 when something is wrong
bool Node::canSend(const Out& x) {              // what is sealed waits until the keys are there
  if (x.type != TEXT && x.type != STOP && x.type != KEY) return true; Keys* k = keysOf(x.to); return k && k->ready;
}
size_t Node::contents(uint8_t* o, size_t n, Out& x) {       // 0: no longer needed
  Contact* c = find(x.to); size_t l = strlen(name);
  if (x.type == REQUEST) { if (!c || !c->k.made) return 0; print(o + n, c->k.pub); memcpy(o + n + 16, name, l); n += 16 + l; }
  if (x.type == ACCEPT) { if (!c || !c->k.made) return 0; o[n++] = c->k.ready; memcpy(o + n, c->k.pub, 32); n += 32; if (c->k.ready) { sealTag(o + n, *c); n += 16 + TAG; } memcpy(o + n, name, l); n += l; }
  if (x.type == KEY) { if (!c) return 0; o[n] = !c->k.tagged; memcpy(o + n + 1, tag, 16); memcpy(o + n + 17, name, l); n += 17 + l; }       // what our labels are made of, and our name
  if (x.type == TEXT) {
    Message* m = nullptr; for (int i = 0; i < nMessages; i++) if (messages[i].number == x.to && messages[i].seq == x.seq && messages[i].state == WAITING) m = &messages[i];
    if (!m) return 0; l = strlen(m->text); if (size_t k = squeeze::pack(m->text, o + n, TEXT_LEN)) return n + k; memcpy(o + n, m->text, l); n += l;
  }
  return n;
}
size_t Node::makePacket(uint8_t* o) {
  mode = M_FAR; answer = twice = false; if (askLeft && past(t(), askNext)) {
    askLeft--; askNext = t() + 12000 + hal.rnd() % 6000; size_t k = head(o, WHO, ANYONE, next()); p24(o + k, number); mode = askLeft & 1 ? M_LONG : M_FAR; sentPackets++; if (!askLeft) touch(false); return k + 3;
  }
  if (!ready()) return 0;
  uint32_t now = t(); size_t n;
  if (lastOut >= 0) { lastTry = lastOut; if (out[lastOut].used) out[lastOut].at = now + lastWait; lastOut = -1; }   // the previous packet has just left
  if (clipWait) { clipAt = now + clipWait; clipWait = 0; }
  if (lastPass >= 0) { if (pass[lastPass].used) pass[lastPass].at = now + lastWait; lastPass = -1; }
  if (nAck || nBack) return 0;
  if (talking == REACHING && past(now, talkAt)) {
    if (callTries >= 6) { talking = SILENT; if (!pressed) toClip(); else talkAt = now; }
    else if (callFirst(find(talkTo), now)) { callTries++; talkAt = now + 9000; sentPackets++; return head(o, WAKE, talkTo, next()); }
    else { callTries++; rang++; talkAt = now + 60000; clipWait = 0; talkWait = 2000 + hal.rnd() % 800; { Contact* c = find(talkTo); mode = c && c->heard && now - c->heardAt < 120000 && c->rssi > -124 && (callTries % 3 || now - c->heardAt < 6000) ? M_FAR : pick(c, callTries - 1); } if (mode == M_LONG) talkWait += 1500; answer = true; n = head(o, VOICE_ON, talkTo, talkSeq); o[n++] = 1; sentPackets++; return n; }
  }
  if (talkWait) { talkAt = now + talkWait; talkWait = 0; }
  if (talking != SILENT || talkFrom) return 0;                                    // texts wait until the talking is over
  if (trial.who && past(now, trial.at)) {
    if (trial.wait) trialDone(false, 0); Contact* c = find(trial.who); if (!c || c->state != FRIENDS || now - trial.startAt > (trial.find ? 1800000u : 3600000u)) trialStop();
    else if (c->k.ready && trial.find) {                  // finding them: a small packet every 2 s or so
      trial.longer = trial.row % 4 == 3; mode = trial.longer ? M_LONG : M_FAR; trial.seq = next(); trial.wait = answer = true; trial.softly = trial.soft; trial.at = now + (trial.longer ? 9000 : 3200) + hal.rnd() % 600; used(); n = head(o, KEY, trial.who, trial.seq); o[n] = 2 | 4 | (trial.soft ? 8 : 0); memcpy(o + n + 1, tag, 16); sentPackets++; return n + 17; }
    else if (c->k.ready) { trial.longer = !trial.longer; mode = trial.longer ? M_LONG : M_FAR; trial.seq = next(); trial.wait = answer = true; trial.sent[trial.longer]++; trial.at = now + 13500 + hal.rnd() % 1500; used(); Out x; x.type = KEY; x.to = trial.who; x.seq = trial.seq; n = contents(o, head(o, KEY, x.to, x.seq), x); o[HEAD] |= 2; sentPackets++; return n; }
  }
  bool text = false; if (clipState == SENDING_FAR && clipWent) for (Out& x : out) if (x.used && x.type == TEXT && past(now, x.at) && canSend(x)) { Contact* c = find(x.to); text |= c && c->heard && !c->asleep && now - c->heardAt < 120000; }
  clipWent = false; if (!text && (n = clipPacket(o, now))) { clipWent = true; sentPackets++; return n; }      // a voice message can take minutes: a text may go between two of its parts
  Out* best = nullptr; for (Out& x : out) if (x.used && past(now, x.at) && canSend(x) && (!best || (best->type == KEY) > (x.type == KEY) || ((best->type == KEY) == (x.type == KEY) && (int32_t)(best->at - x.at) > 0))) best = &x;      // labels can wait, texts not
  Pass* help = nullptr; if (!fastOn) for (Pass& x : pass) if (x.used && past(now, x.at) && (!help || (int32_t)(help->at - x.at) > 0)) help = &x;
  if (help && (!best || (int32_t)(best->at - help->at) > 0)) return passPacket(o, *help, now);
  if (best) {
    Out& x = *best; Contact* c = x.to == ANYONE ? nullptr : find(x.to);
    bool close = near(c); if (x.close && !close && x.type == TEXT && x.tries > 4) x.tries = 4; x.close = close;      // was here a moment ago, now silent: they walked out of the reach of FAR. Now the rounds in LONG begin
    // Through others: when they are known to be there, or every second try when the friend is silent, or after four tries to one who was here a moment ago
    if (x.to != ANYONE && !x.called && x.mesh && x.tries && !x.carried) silent(x.next);
    bool route = c && c->meshAt && now - c->meshAt < 1800000 && company(x.to, 170000); for (Path& r : paths) route |= r.dest == x.to && now - r.at < 900000; bool here = c && c->heard && now - c->heardAt < 120000 && !c->asleep;
    if (x.to != ANYONE && !x.called) { x.mesh = here ? x.tries >= 4 && x.tries & 1 : route ? x.tries % 6 != 5 : x.tries & 1; if (x.type == WHO || x.type == SLEEPING || (!company(x.to, 6 * 3600000u) && (here || x.tries % 4 != 3))) x.mesh = false; }     // nobody else known: only now and then
    if (x.to != ANYONE && x.mesh) {
      unanswered(x, 0, 0);
      bool known = false; if (!x.called) x.next = nextHop(x.to, 0, 0, x.tries, known); else known = x.next != ANYONE;
      if (!x.called && mustCall(x.next)) { x.called = true; x.callAt = now; x.at = now + 9000; lastOut = &x - out; lastWait = 6500; return callNear(o, x.next); }
      x.called = false; wiring = &x; n = contents(o, meshHead(o, x.type, 0, x.to, x.seq, x.next), x); if (!n) { x.used = false; return 0; }
      mode = modeTo(x.next, x.tries); twice = mode == M_LONG && n + SEAL <= (size_t)MAX_CODED; x.tries++; x.carried = false;
      // long enough to hear someone pass it on. Once we do, meshIn() waits for the answer from the far end
      uint32_t w = (mode == M_LONG ? 5500 + 33 * (uint32_t)(n + SEAL) : 1500) + (known ? 6000 : company(x.to, 600000) ? 13000 : 1000); if (x.tries >= 12 && !(c && c->calling && x.tries < 24)) w += x.tries < 20 ? 120000 : 600000;
      if ((x.type == REMOVE || x.type == STOP) && x.tries >= 6) x.used = false;
      x.at = now + w + hal.rnd() % 4000; answer = true; if (x.used) { lastOut = &x - out; lastWait = x.at - now; } sentPackets++; return n;
    }
    // asleep, or silent for so long that they must be in standby by now: wake them first
    bool fresh = c && !c->heard && c->state == FRIENDS && wakeOf(c) < WAKE_CHANNELS;      // we were switched on a moment ago
    bool quick = x.type == TEXT && !x.called && !x.tries && ((maybeUp(c) && now - c->heardAt > 170000) || fresh) && !(c->quickAt && now - c->quickAt < 60000); if (quick) c->quickAt = mark(now);
    bool missed = c && !x.called && c->heard && !c->asleep && x.type != SLEEPING && x.tries % 5 == 4 && x.tries < 10 && now - c->heardAt > 20000;      // they were here a moment ago: perhaps we missed their good night
    if (c && !quick && (!x.called || (c->calling && c->calls % 2)) && (missed || c->asleep || (c->heard ? now - c->heardAt > 170000 : x.tries > (x.type == REQUEST ? 3 : 0) || (fresh && c->quickAt)))) {
      x.called = true; x.at = now + 9000; if (helloLast && now - helloLast < 15000 && helloAt - now > 12000) { helloAt = now + 12000; helloLast = 0; }      // the call goes first; our name did not get out yet, perhaps
      callCh = wakeOf(c) < WAKE_CHANNELS && c->calls % 2 == 0 ? wakeOf(c) : homeChannel(c->real); c->calls++; if (!missed) c->calling = true; touch(false);
      lastOut = &x - out; lastWait = 6500; mode = M_CALL; sentPackets++; return head(o, WAKE, x.to, next());
    }
    x.called = false; wiring = &x; n = contents(o, head(o, x.type, x.to, x.seq), x); if (!n) { x.used = false; return 0; }
    mode = quick && fresh ? M_FAR : x.type == TEXT || near(c) ? pick(c, x.tries) : x.type == REQUEST && c && !c->heard && x.tries < 4 ? (x.tries == 2 ? M_LONG : M_FAR) : x.tries & 1 ? M_LONG : M_FAR;      // someone new is mostly close by and awake
    x.tries++;
    // 2.4 s, 3 s, 4 s, 7 s ... then every 2 and later 10 minutes (texts and requests wait until the friend is back in range)
    uint32_t w = (x.tries < 8 ? 1800 + (300u << x.tries) : x.tries < 12 ? 120000 : 600000) + (mode == M_LONG ? 2500 + 40 * (uint32_t)n : 0); x.at = now + w + hal.rnd() % (w / 2);
    if (near(c) && x.tries < 14 && w > 5000) { x.at = now + 4000 + hal.rnd() % 2000 + (mode == M_LONG ? 40 * (uint32_t)n : 0); }   // they were here a moment ago: probably interference, so keep at it
    if (c && c->calling && x.tries < 24) x.at = now + 6000 + hal.rnd() % 2000 + (mode == M_LONG ? 40 * (uint32_t)n : 0);   // keep calling for a few minutes
    // LONG texts go out twice, then there is time for the answer, then twice again: one round takes 12 s. After 12 rounds only now and then
    twice = x.type == TEXT && mode == M_LONG && n + SEAL <= (size_t)MAX_CODED; if (twice && x.tries < 12) x.at = now + 5500 + 33 * (uint32_t)(n + SEAL) + hal.rnd() % 1500;   // counted from the start of the second copy
    if (quick) { x.tries = 0; if (mode == M_FAR) x.at = now + 2600 + hal.rnd() % 600; }
    if (x.type == WHO) x.used = false;
    if (x.type == SLEEPING) { x.at = now + 1200; if (x.tries >= 2) x.used = false; }
    if ((x.type == REMOVE || x.type == STOP) && x.tries >= 6) x.used = false;
    answer = x.to != ANYONE; if (x.used) { lastOut = &x - out; lastWait = x.at - now; }
    sentPackets++; return n;
  }
  if (sharingWith() && fix.ok) {                // now and then through the others, for friends who are out of our own reach
    int origins = 1; for (Path& r : paths) origins += r.dest && now - r.at < 300000; bool far = false;
    for (int i = 0; i < nContacts; i++) far |= contacts[i].sharing && (!contacts[i].heard || now - contacts[i].heardAt > 60000);
    if (far && now - shareAt > 40000 && company(0, 180000) && (!meshPosAt || now - meshPosAt > 60000u + 15000u * origins)) {
      uint16_t q = next(); n = whereAmI(o, meshHead(o, POSITION, 0, ANYONE, q, ANYONE), q);
      mode = ++meshPos % 3 == 0 ? M_LONG : M_FAR; meshPosAt = now + hal.rnd() % 8000; sentPackets++; return n;
    }
  }
  if (sharingWith() && fix.ok) {
    double moved = metres(fix, lastSent); uint32_t gap = now - posAtMs;
    if (!posAtMs || gap > 60000 || (gap > posGap && moved > 15) || (sought() && gap > 5000 && (moved > 3 || gap > 15000))) {
      uint16_t q = next(); n = whereAmI(o, head(o, POSITION, ANYONE, q), q);
      bool lost = false; for (int i = 0; i < nContacts; i++) lost |= contacts[i].sharing && (!contacts[i].heard || now - contacts[i].heardAt > 90000);
      mode = lost && ++broadcasts % 3 == 0 ? M_LONG : M_FAR; posAtMs = now; int around = 1; for (Near& r : nears) around += r.number && now - r.at < 180000; around = around < 2 ? 2 : around > 5 ? 5 : around; posGap = (9000 + hal.rnd() % 5000) * around / 2;      // more Hails around: less often, so that texts get their turn
      lastSent = fix; sentPackets++; return n;
    }
  }
  bool woken = false; for (Out& o : out) if (o.used && o.called) { const Contact* c = find(o.to); woken |= c && (c->asleep || o.tries < 3); }       // we are waking someone: our name can wait until they have the text
  if (past(now, helloAt) && (!woken || sayMine || now - helloAt > 15000)) {
    helloLast = now;
    helloAt = now + 240000 + hal.rnd() % 120000; bool only = sayMine && !visible; if (!visible && !sayMine) return 0; if (sayMine) broadcasts = 0; sayMine = false;
    n = head(o, HELLO, ANYONE, next()); p24(o + n, label()); n += 3; size_t l = only ? 0 : strlen(name); memcpy(o + n, name, l); mode = ++broadcasts & 1 ? M_FAR : M_LONG; sentPackets++; return n + l;
  }
  return 0;
}

void Node::received(const uint8_t* p, size_t n, int rssi, uint8_t how) {
  bool torn = how & 0x80; how &= 0x7F; if (torn && (n < HEAD || (p[2] & 15) != TALK)) return;
  if (n < HEAD || n > (size_t)MAX_PACKET || p[0] != 'M' || p[1] != 'z' || (p[2] >> 4 != OPEN && p[2] >> 4 != SEALED)) return;
  bool sealed = p[2] >> 4 == SEALED; Type ty = Type(p[2] & 15); uint32_t to = fromWire(g24(p + 3)), from = fromWire(g24(p + 6)); uint16_t dev = g16(p + 9), s = g16(p + 11); uint32_t ctr = (uint32_t)dev << 16 | s;
  uint8_t clean[MAX_PACKET]; const uint8_t* b = p + HEAD; size_t l = n - HEAD; uint32_t now = t(); gotPackets++; if (sealed && ty == HELLO) ty = KEY;
  if (ty == MESH) { if (!viaNow) meshIn(p, n, rssi, how); return; }
  if (ty == TALK) { if (sealed) talkIn(p, n, rssi, torn); return; }
  if (from == number) {                       // our own label, or someone else has your number
    if (sealed || dev == device || g24(p + 6) > NUMBER_MAX) return;
    askLeft = 0; if (!nContacts && !picked && device > dev) newNumber(); else if (!numberClash) { numberClash = true; touch(false); }
    return;
  }
  if (!from || from == ANYONE) return;
  // Between friends only sealed packets count. What cannot be opened is as if it had never come
  if (!sealed && ty != HELLO && ty != WHO && ty != REQUEST && ty != ACCEPT && ty != REMOVE && ty != ACK && ty != WAKE && ty != SLEEPING) return;
  if (!sealed && from > NUMBER_MAX && ty != WHO && ty != SLEEPING && ty != WAKE && ty != ACK) return;
  if (ty == ACK && !viaNow) arrivedAt(to, from, s, dev, sealed);
  if (sealed && to == number && ty != POSITION) {        // under a plain number it can be anyone with that number: whose keys fit?
    if (g24(p + 6) <= NUMBER_MAX) { size_t k = l; uint32_t w = opener(from, [&](uint32_t n) { size_t j = k; if (!unseal(ty, n, ctr, b, j, clean)) return false; l = j; return true; }); if (w) { from = w; b = clean; } else { if (!unseal(ty, from, ctr, b, l, clean)) return; b = clean; } }
    else { if (!unseal(ty, from, ctr, b, l, clean)) return; b = clean; }
  }
  const uint32_t real = g24(p + 6) <= NUMBER_MAX ? g24(p + 6) : 0; bool fresh = false;
  if (!sealed && real && to == number && (ty == REQUEST || ty == ACCEPT)) { uint32_t w = whichOne(real, ty, b, l); if (w) from = w; else if (ty == ACCEPT) return; else if (find(from)) { do from = 1 + hal.rnd() % 999999; while (find(from)); fresh = true; } }     // someone new with a number that a friend already has
  else if (!sealed && real && ty == REMOVE) { for (int i = 0; i < nContacts; i++) if (contacts[i].real == real && !contacts[i].k.ready) from = contacts[i].number; }
  else if (!sealed && real && ty == HELLO && l >= 3) { uint32_t w = fromWire(g24(b)); if (w <= NUMBER_MAX) from = w; else if (Contact* c = find(from)) if (c->k.tagged) from = w; }       // the label tells more than the number
  if (ty == REMOVE && !sealed) if (Keys* k = keysOf(from)) if (k->ready) return;
  if (!viaNow) { if (ty == HELLO && l < 3) return; if (ty == HELLO) { uint32_t w = fromWire(g24(b)); heardFrom(w, rssi, p[13], false, w > NUMBER_MAX && !findReal(real) ? real : 0); } else heardFrom(from, rssi, p[13], ty == SLEEPING); }
  char txt[TEXT_LEN + 1]; size_t skip = ty == HELLO ? 3 : ty == REQUEST ? 16 : ty == ACCEPT ? (l && b[0] ? 49 + TAG : 33) : ty == KEY ? 17 : 0; if (l < skip) return; size_t tl = l - skip > (size_t)TEXT_LEN ? (size_t)TEXT_LEN : l - skip; memcpy(txt, b + skip, tl); txt[tl] = 0; if (ty == TEXT && squeeze::Model::packed(b, tl)) tl = squeeze::unpack(b, tl, txt, TEXT_LEN); for (size_t i = 0; i < tl; i++) if ((uint8_t)txt[i] < 32) txt[i] = ' ';
  Contact* c = find(from);
  if (c && viaNow) {                          // it came through others: they are there, but not in our own reach
    if (!c->lastSeen() || now - c->lastSeen() > 120000) for (Out& o : out) if (o.used && o.to == from && o.tries > 1) { o.at = now + 300 + hal.rnd() % 2000; o.tries = 0; o.called = false; }
    c->hops = hopsNow; c->meshAt = now; c->calling = false; if (c->state == FRIENDS && ty != POSITION) used(); changed++;
  } else if (c) {
    if (p[13] < WAKE_CHANNELS) c->wakeCh = p[13];
    bool night = ty == SLEEPING; c->asleep = night;
    if (!night && (c->calling || !c->heard || now - c->heardAt > 20000))  // back in range: send what is waiting now, not at the next retry
      for (Out& o : out) if (o.used && o.to == from && (o.tries > 1 || o.called || c->calling)) { o.at = now + 100 + hal.rnd() % 700; o.tries = 0; o.called = false; if (&o - out == lastOut) lastOut = -1; }
    if (!night) {
      if (c->calling && talking == REACHING && talkTo == from && !talkWait) { talkAt = now + 100; if (how == M_LONG) rang = 0; } if (c->calling && clipState == CALLING && clipTo == from) clipAt = now + 100;      // they are awake: go on at once
      dropCall |= c->calling; c->calling = false; c->calls = 0; }
    if (c->state == FRIENDS && ty != HELLO && ty != POSITION && !night) used();
    if (trial.find && from == trial.who && sealed) { trial.rssi = rssi; trial.n++; }      // whatever they send tells how strong it is
    c->heard = true; c->heardAt = now; c->rssi = rssi; if (!sealed) c->device = dev; c->hops = 0; changed++;
  }
  auto theirName = [&](Contact* k) { if (k && tl && !k->renamed && strncmp(k->name, txt, NAME_LEN)) { copy(k->name, txt, NAME_LEN); touch(); } };

  if (ty == SLEEPING) return;
  if (ty == HELLO) {
    if (!tl) return;                                                          // only says that a number is taken
    if (!real) return; if (c && !c->k.ready) theirName(c); int i = 0; while (i < nNearby && nearby[i].number != real) i++;
    if (i == nNearby) { if (nNearby < MAX_NEARBY) nNearby++; else { i = 0; for (int j = 1; j < nNearby; j++) if ((int32_t)(nearby[i].at - nearby[j].at) > 0) i = j; } }
    nearby[i].number = real; nearby[i].at = now; nearby[i].rssi = rssi; copy(nearby[i].name, txt, NAME_LEN); touch(false); return;
  }
  if (ty == WHO && l == 3) { if (g24(b) == number && ready()) { sayMine = true; helloAt = now + 100 + hal.rnd() % 800; } return; }       // somebody wants to take our number
  if (ty == WHO) { if (visible) { uint32_t w = now + 200 + hal.rnd() % 2500; if ((int32_t)(helloAt - w) > 0) helloAt = w; } return; }
  if (ty == POSITION) {
    if (!c || c->state != FRIENDS || !sealed) return; int k = listed(b, l), me = -1; for (int i = 0; i < k; i++) if (fromWire(g24(b + 2 + 3 * i)) == number) me = i; if (me < 0 || (c->posCtr && (int32_t)(ctr - c->posCtr) <= 0)) return;
    const uint8_t* w = b + 2 + 3 * k; c->posKeySeen = b[0]; if (w[0] >> me & 1) {         // our copy of the key is in here
      uint8_t key[16]; wrap(key, w + 1 + 16 * bits(w[0] & ((1 << me) - 1)), from, number, ctr); if (!openPosition(key, from, ctr, b, l, clean)) return; memcpy(c->posKey, key, 16); c->posKeyId = b[0];
    } else if (c->posKeyId != b[0] || !openPosition(c->posKey, from, ctr, b, l, clean)) return;
    c->hasMine = clean[10] >> me & 1;
    c->posCtr = ctr;
    c->pos.lat = g32(clean); c->pos.lon = g32(clean + 4); c->pos.kmh = clean[8]; c->pos.battery = clean[9]; c->pos.ok = true; c->posAt = now; c->live = true; touch(false); return;
  }
  if (to != number) return;
  if (ty == VOICE) {
    if (!c || c->state != FRIENDS || l < 5) return;
    uint16_t id = g16(b); int i = b[2] & 0x7F, k = b[3]; size_t m = l - 4;
    if (k < 1 || k > CLIP_PARTS || i >= k || m > (size_t)CLIP_PART || (i < k - 1 && m != (size_t)CLIP_PART)) return;
    if (inFrom != from || inId != id || inParts != k) { inFrom = from; inId = id; inParts = k; inGot = 0; inN = 0; inDone = false; for (int j = 0; j < nMessages; j++) if (messages[j].number == from && messages[j].seq == id && messages[j].state == INCOMING) { inDone = true; inGot = k == 32 ? 0xFFFFFFFF : (1u << k) - 1; } }
    if (how == M_FAR) fastOn = false; if (fastOn) fastUntil = now + 45000;                       // they gave up on the fast mode
    if (!inDone) { memcpy(clipIn + i * CLIP_PART, b + 4, m); inGot |= 1u << i; if (i == k - 1) inN = i * CLIP_PART + m; }
    bool all = inGot == (k == 32 ? 0xFFFFFFFF : (1u << k) - 1);
    if (all && !inDone) { inDone = true; if (fastOn) fastUntil = now + 20000; lastClip = id; char s[40]; snprintf(s, sizeof s, "%cVoice message, %d s", VOICE_MARK, (int)(inN * 8 / 1300)); addMessage(from, id, INCOMING, s); if (c->unread < 99) c->unread++; used(); hal.clip(from, clipIn, inN); touch(); }
    if (all || b[2] & 0x80) { gotFor = from; gotId = id; gotMap = inGot; hurry |= fastOn; }
    return;
  }
  if (ty == VOICE_GOT && l == 4) { if (from == talkTo) talkGot(b); return; }
  if (ty == VOICE_GOT) {
    if (l < 6 || from != clipTo || g16(b) != clipId || (clipState != SENDING_FAST && clipState != SENDING_FAR)) return;
    if (fastOn) fastUntil = now + 45000;
    left &= ~(uint32_t)g32(b + 2); rounds = 0; gotAny = true; clipAt = now; startRound(); if (!left) { clipState = ARRIVED; if (fastOn) fastUntil = now + 20000; } touch(false); return;
  }
  if (ty == ACK) {
    if (trial.wait && sealed && from == trial.who && s == trial.seq) { trialDone(true, rssi); if (trial.find) trial.at = now + 300 + hal.rnd() % 400; else trial.at -= 4500; return; }      // the next one after about ten seconds, but an answer may take longer
    if (talking == REACHING && sealed && from == talkTo && s == (uint16_t)talkSeq) { talking = LIVE; fastOn = true; fastUntil = now + 60000; talkAt = reportAt = now; talkWait = 0; touch(false); return; }
    if (clipState == CALLING && sealed && from == clipTo && s == clipId) { clipState = SENDING_FAST; fastOn = true; fastUntil = now + 45000; clipAt = now + 200; rounds = 0; startRound(); touch(false); return; }
    for (Out& o : out) if (o.used && (sealed ? o.to == from : realOf(o.to) == from) && o.seq == s && (sealed || o.type == REQUEST || o.type == ACCEPT || o.type == REMOVE)) {
      if (!sealed) c = find(o.to); if (o.type == ACCEPT && c && !c->k.ready) { o.at = now + 9000 + hal.rnd() % 3000; continue; }       // done only when their key is here
      if (o.type == KEY && c) { c->k.knowsMe = true; touch(); }
      if (o.type == TEXT) for (int i = 0; i < nMessages; i++) if (messages[i].number == from && messages[i].seq == s && messages[i].state == WAITING) { messages[i].state = DELIVERED; touch(); }
      o.used = false;
    }
    return;
  }
  if ((ty == TEXT || ty == VOICE_ON) && (!c || c->state != FRIENDS)) return;   // strangers cannot write to you, and get no tick
  if (ty == REQUEST && !c && nContacts == MAX_CONTACTS) return;
  if ((ty == WAKE || ty == VOICE_ON) && sealed && c && !newer(ty == WAKE ? c->wakeCtr : c->callCtr, ctr)) return;
  if (ty == VOICE_ON && nAck && ack[0].voice && ack[0].to == from) nAck--, memmove(ack, ack + 1, nAck * sizeof(Ack));      // they called again before we could answer: one answer is enough
  if (nAck < 8) { int i = nAck++; if (ty == VOICE_ON) { memmove(ack + 1, ack, i * sizeof(Ack)); i = 0; }      // a voice call first: they start as soon as they have the answer
    ack[i] = {from, viaNow, s, dev, how, sealed, g24(p + 6), g24(p + 3), ty == VOICE_ON}; } else if (ty == VOICE_ON) return;
  if (ty == WAKE && !sayMine && (int32_t)(helloAt - now) < 9000) helloAt = now + 9000;                     // they have something for us: listen, our name can wait
  if (ty == WAKE) return;                     // the answer is all they need
  if (ty == VOICE_ON && l) expectAt = mark(now);
  if (ty == VOICE_ON) { if (fastOn) fastUntil = now + 45000; else if (!enterFast) enterFast = 1; hurry = true; return; }
  if (duplicate(from, sealed ? ctr : ctr | 0x80000000u)) return;             // the answer got lost: answer again, do nothing twice
  switch (ty) {
    case REQUEST:
      if (!c) { c = make(from); c->real = real; (void)fresh; c->state = ASKS_ME; if (viaNow) { c->hops = hopsNow; c->meshAt = now; } else { c->heard = true; c->heardAt = now; c->rssi = rssi; } c->device = dev; }
      if (c->state == NONE) c->state = ASKS_ME;
      if (c->state == ASKS_ME) { c->k = Keys(); memcpy(c->k.print, b, 16); c->k.printed = true; }
      else if (c->state == ASKED) { memcpy(c->k.print, b, 16); c->k.printed = true; c->state = FRIENDS; drop(REQUEST, from); queue(ACCEPT, from); }      // you asked each other
      else if (c->k.printed && secret::same(c->k.print, b, 16)) queue(ACCEPT, from);
      else break;
      theirName(c); touch(); break;
    case ACCEPT: {
      if (!c || (c->state != ASKED && c->state != FRIENDS) || !c->k.made) break; uint8_t f[16]; print(f, b + 1); bool new_ = false;
      if (!c->k.ready) { if (c->k.printed ? !secret::same(f, c->k.print, 16) : c->state != ASKED) break; if (!agree(*c, b + 1)) break; memcpy(c->k.print, f, 16); c->k.printed = true; c->state = FRIENDS; drop(REQUEST, from); new_ = true; }
      else if (!secret::same(f, c->k.print, 16)) break;                       // the first key counts
      if (!b[0]) queue(ACCEPT, from);                                         // they do not have ours yet
      else { drop(ACCEPT, from); if (openTag(b + 33, *c)) { nameNears(); if (!c->k.knowsMe) queue(KEY, from); } }
      if (new_) theirName(c); touch(); break;
    }
    case KEY: if (c && c->state == FRIENDS) { bool seek = b[0] & 4 && c->k.tagged && !memcmp(c->k.tag, b + 1, 16);      // somebody looks for us, every 2 s: nothing to keep
        memcpy(c->k.tag, b + 1, 16); c->k.tagged = true; c->labels.ok = false; nameNears(); if (b[0] & 2) used(); if (b[0] & 4) { if (!sought() || soughtBy != from) posAtMs = 0; soughtBy = from; soughtTill = now + 25000; softTill = b[0] & 8 ? now + 6000 : 0; } if (b[0] & 1) queue(KEY, from); else c->k.knowsMe = true; theirName(c); touch(!seek);
      } break;
    case REMOVE: if (c) { drop(TEXT, from); drop(ACCEPT, from); drop(STOP, from); drop(REQUEST, from); c->state = NONE; drop(KEY, from); if (c->sharing) { c->sharing = false; if (sharingWith()) newPosKey(); } c->live = false; c->pos.ok = false;
        for (int i = 0; i < nMessages; i++) if (messages[i].number == from && messages[i].state == WAITING) { memmove(&messages[i], &messages[i + 1], (nMessages - i - 1) * sizeof(Message)); nMessages--; i--; }
        touch(); } break;
    case TEXT: for (int i = 0; i < nMessages; i++) if (messages[i].number == from && messages[i].seq == s && messages[i].state == INCOMING) return;      // seen before the last restart
      addMessage(from, s, INCOMING, txt); if (c->unread < 99) c->unread++; break;
    case STOP: if (c) { c->live = false; c->pos.ok = false; touch(false); } break;
    default: break;
  }
}

// ---------------------------------------------------------------- live speech
// TALK contents: which talk 1 | flags 1 | time of the first frame 2 | check of the header (FAR) or number of frames in the burst (CLEAR) 1 | frames.
// flags: 1 clear, 2 the next burst is clear, 4 the end, 8 this packet repairs one lost other, 16.. which of the burst.
// FAR frames are followed by one check for every two frames, so a damaged packet still gives what is good in it. The place of seq holds a part of the check value.
bool Node::callFirst(const Contact* c, uint32_t now) {        // asleep, or silent for long: wake them
  if (!c || (!callTries && maybeUp(c)) || (wakeAt_ && now - wakeAt_ < 25000) || !(c->asleep || (c->heard && now - c->heardAt > (callTries == 3 ? 20000 : 170000)))) return false;      // three calls without an answer: perhaps we missed their good night
  wakeAt_ = mark(now); if (c->asleep) rang = 0; Contact* k = find(c->number); callCh = wakeOf(k) < WAKE_CHANNELS && k->calls % 3 == 0 ? wakeOf(k) : homeChannel(k->real); k->calls++; k->calling = true; mode = M_CALL; return true;
}
bool Node::talkStart(uint32_t n) {
  Contact* c = find(n); if (!c || c->state != FRIENDS || !c->k.ready || busyTalking() || talkFrom) return false; uint32_t now = t(); used();
  if (tellTo) { tellTo = 0; tellAgain = 0; hurry = true; }
  said.clear(); clipN = 0; pressed = true; saidEnd = false; keepable = true; liveFrames = 0; burstK = -1; talkTo = n; do talkSeq = full(next()); while (!(talkSeq & 255)); talkId = talkSeq; callTries = rang = 0; talkAt = reportAt = now; talkEnd = NOT_YET; nextHow = 1; talkWait = 0; wakeAt_ = 0; clipState = NO_CLIP;
  if (wantFrom != n || now - wantAt > 120000) wantClear = false;
  if (fastOn && (int32_t)(fastUntil - now) < 5000) fastOn = false;      // about to end, and theirs may have ended already: call them again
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
  uint32_t now = t(); if (talking == CHECKING && now - talkAt > 0x7FFFFFFF && endsLeft && burstK < 0 && now - endSentAt > 1800) {      // no word from them: say once more that it is over. Their answer comes in the second after, so listen in between
    endsLeft--; burstK = 1000; size_t n = head(o, TALK, talkTo, 0); o[n] = talkId; o[n + 1] = 4; p16(o + n + 2, said.clock); o[n + 4] = 0; how = endsLeft == 1 ? 4 - nextHow : nextHow; endSentAt = now; sentPackets++;      // they listen for the kind we announced last, and after 5.5 s without it for the other one
     return sealSpeech(o, n + 5, talkTo); }
  if (talking != LIVE || saidEnd) { burstK = -1; return 0; }
  if (burstK < 0) { int k = said.same(); bool clear = said.n && said.at(0).q; if (!said.n && pressed) return 0; if (!said.n && !pressed) k = 0;
    int most = clear ? CLEAR_FRAMES * CLEAR_PACKETS : FAR_FRAMES; burstFrames = k > most ? most : k; burstPackets = clear ? (burstFrames + CLEAR_FRAMES - 1) / CLEAR_FRAMES + 1 : 1; burstK = 0; memset(parity, 0, sizeof parity); }
  if (burstK >= burstPackets) { said.drop(burstFrames); burstK = -1; if (!said.n && !pressed) { saidEnd = true; endsLeft = 4; endSentAt = now; talking = CHECKING; talkAt = now + 9000; } return 0; }
  bool clear = burstFrames && said.at(0).q, fix_ = clear && burstK == burstPackets - 1; Quality nextQ = said.n > burstFrames ? Quality(said.at(burstFrames).q) : pressed ? quality() : FARQ; bool end = !pressed && said.n == burstFrames;
  size_t n = head(o, TALK, talkTo, 0); int at = clear ? burstK * CLEAR_FRAMES : 0; o[n] = talkId; o[n + 1] = clear | nextQ << 1 | end << 2 | fix_ << 3 | burstK << 4; uint16_t when = burstFrames ? said.at(fix_ ? 0 : at).at : said.clock; p16(o + n + 2, when); uint8_t* d = o + n + 5; sentPackets++; fastUntil = now + 60000;
  if (clear) {
    o[n + 4] = burstFrames; how = 3; if (!end) nextHow = nextQ ? 3 : 1; if (fix_) { memcpy(d, parity, sizeof parity); burstK++; return sealSpeech(o, n + 5 + sizeof parity, talkTo); }
    int k = burstFrames - at; if (k > CLEAR_FRAMES) k = CLEAR_FRAMES; for (int i = 0; i < k; i++) memcpy(d + i * 45, said.at(at + i).d, 45); for (int i = 0; i < k * 45; i++) parity[i] ^= d[i]; burstK++; return sealSpeech(o, n + 5 + k * 45, talkTo);
  }
  how = burstFrames ? 1 : nextHow; if (!end) nextHow = nextQ ? 3 : 1;      // nothing left but the end: the way they expect it
  for (int i = 0; i < burstFrames; i++) memcpy(d + i * 13, said.at(i).d, 13); size_t l = burstFrames * 13; burstK++; return sealSpeech(o, n + 5 + l + (burstFrames + 1) / 2, talkTo);
}
void Node::hearFrames(Quality q, uint16_t at, const uint8_t* d, int k) { for (int i = 0; i < k; i++) { hal.sound(q, at + i * speech::UNITS[q], d + i * speech::BYTES[q]); hadUnits += speech::UNITS[q]; } }
void Node::talkIn(const uint8_t* p, size_t n, int rssi, bool torn) {
  uint8_t o[MAX_PACKET]; uint32_t from = fromWire(g24(p + 6)), now = t(), good = 0; if (n < HEAD + 5 || fromWire(g24(p + 3)) != number || from == number) return; if ((talking != SILENT && talking != CHECKING) || ((p[HEAD + 1] & 1) && torn)) return; size_t all = 0; auto open = [&](uint32_t who) { memcpy(o, p, n); return (all = openSpeech(o, n, who, good)) > 0; };
  if (g24(p + 6) <= NUMBER_MAX) from = opener(from, open); else if (!open(from)) return; Contact* c = from ? find(from) : nullptr; if (!c || c->state != FRIENDS) return; const uint8_t* b = o + HEAD; uint8_t fl = b[1]; bool clear = fl & 1; uint16_t at = g16(b + 2); size_t l = all - HEAD - 5; const uint8_t* d = b + 5;
  uint32_t which24 = ((uint32_t)g16(o + 9) << 8 | b[0]) << 8; if (c->talkCtr && (int32_t)(which24 - c->talkCtr) < 0) return; c->talkCtr = which24;      // an old recording
  if (talkFrom != from || hearId != b[0]) {
    if (from == lastHearFrom && b[0] == lastHearId && !talkFrom && ended && now - lastHearAt < 60000) return;             // that one has ended
    if (talkFrom) hearStop(now); if (talking == CHECKING) { talking = SILENT; talkEnd = HEARD; }
    talkFrom = from; hearId = b[0]; ear = false; gotEnd = false; if (b[0] != lastHearId || from != lastHearFrom) hadUnits = 0; gotUnits = hadUnits; hadAt = at; toldAt = now - 60000; partHave = 0; flipAt = now; talkRssi = rssi; hal.hear(from); touch(false);
  }
  expectAt = 0; used(); heardTalk = now; flipAt = now; ear = fl & 2; talkRssi = (talkRssi * 3 + rssi) / 4; fastOn = true; fastUntil = now + 45000; c->heard = true; c->heardAt = now; c->rssi = rssi;
  if (!clear) {
    int k = l / 13; if (k > FAR_FRAMES) return; for (int i = 0; i < k; i += 2) { int m = i + 1 < k ? 2 : 1; if (good >> i / 2 & 1) hearFrames(FARQ, at + i * 4, d + i * 13, m); }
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
size_t Node::meshHead(uint8_t* o, Type ty, uint8_t hops, uint32_t to, uint16_t s, uint32_t next) {        // for what we send ourselves
  head(o, MESH, to, s); o[HEAD] = (ty == KEY ? HELLO : ty) << 4 | hops; p24(o + HEAD + 1, number); p24(o + HEAD + 4, next); return MESH_HEAD;
}
size_t Node::rawMesh(uint8_t* o, bool sealed, Type ty, uint8_t hops, uint32_t wTo, uint32_t wFrom, uint16_t dev, uint16_t s, uint32_t next) {      // for others: sender and receiver stay as they came
  head(o, MESH, wTo, s); o[2] = (sealed ? SEALED : OPEN) << 4 | MESH; p24(o + 6, wFrom); p16(o + 9, dev); o[HEAD] = (ty == KEY ? HELLO : ty) << 4 | hops; p24(o + HEAD + 1, label()); p24(o + HEAD + 4, toWire(next)); return MESH_HEAD;
}
void Node::heardFrom(uint32_t n, int rssi, uint8_t ch, bool night, uint32_t real) {
  Near* x = nearOf(n); if (real && real != n) if (Near* y = nearOf(real)) if (y != x) { if (x) *x = Near(); x = y; for (Path& r : paths) if (r.via == y->number) r.via = n; y->number = n; }      // the same one with a new label
  uint32_t now = t();
  if (!night && (!x || now - x->at > 600000)) for (Out& o : out) if (o.used && o.to != n && o.to != ANYONE && o.tries > 2) { Contact* c = find(o.to); if (c && c->heard && now - c->heardAt < 120000) continue; o.at = now + 500 + hal.rnd() % 3000; o.tries = 1; o.called = false; }     // someone new who may pass on what is waiting
  if (!x) { x = nears; for (Near& y : nears) if (!y.number) { x = &y; break; } else if (now - y.at > now - x->at) x = &y; *x = Near(); x->number = n; x->rssi = rssi; }
  if (real) x->real = real; x->rssi = (x->rssi + rssi) / 2; x->at = now; x->asleep = night; x->calls = x->missed = 0; if (ch < WAKE_CHANNELS) x->wakeCh = ch;
  if (night) return;                                                           // someone we called is awake: go on at once
  for (Out& o : out) if (o.used && o.mesh && o.called && o.next == n) o.at = now + 100; for (Pass& q : pass) if (q.used && q.called && q.next == n) q.at = now + 100;
}
// Someone we heard under a label has become a friend, so we know now who that was. Without this they would look like somebody else nearby who could pass on a text to them.
void Node::nameNears() {
  for (Near& x : nears) {
    if (x.number <= NUMBER_MAX) continue; uint32_t old = x.number, w = fromWire(old); if (w == old && x.real) if (Contact* c = findReal(x.real)) if (c->k.tagged && !twin(*c)) w = c->number;      // a label from before their clock was right
    if (w == old) continue;
    for (Path& r : paths) { if (r.via == old) r.via = w; if (r.dest == old) r = Path(); }
    Near* y = nullptr; for (Near& z : nears) if (z.number == w) y = &z;
    if (w == number) x = Near(); else if (!y) x.number = w; else { if ((int32_t)(x.at - y->at) > 0) { *y = x; y->number = w; } x = Near(); }
  }
}
void Node::learn(uint32_t dest, uint32_t via, uint8_t hops) {
  if (dest == number || !dest || dest == ANYONE) return; uint32_t now = t(); Path* x = nullptr; for (Path& r : paths) if (r.dest == dest) x = &r;
  if (x && x->via != via && x->hops < hops && now - x->at < 60000) return;       // the shorter one, unless it is old
  if (!x) { x = paths; for (Path& r : paths) if (!r.dest) { x = &r; break; } else if (now - r.at > now - x->at) x = &r; }
  x->dest = dest; x->via = via; x->hops = hops; x->at = now;
}
bool Node::company(uint32_t except, uint32_t within) { for (Near& x : nears) if (x.number && x.number != except && t() - x.at < within) return true; return false; }
bool Node::mustCall(uint32_t n) { Near* x = n == ANYONE ? nullptr : nearOf(n); return x && (x->asleep || t() - x->at > 170000); }
void Node::silent(uint32_t n) { Near* x = n == ANYONE ? nullptr : nearOf(n); if (!x || (x->missed < 9 && ++x->missed < 2)) return; for (Path& r : paths) if (r.via == n) r = Path(); }     // twice: forget the paths through them
size_t Node::callNear(uint8_t* o, uint32_t n) {
  Near* x = nearOf(n); callCh = x && x->wakeCh < WAKE_CHANNELS && (n > NUMBER_MAX || x->calls % 3 == 0) ? x->wakeCh : homeChannel(realOf(n)); if (x) x->calls++; mode = M_CALL; sentPackets++; return head(o, WAKE, x && x->real && x->missed & 1 ? x->real : n, next());      // no answer to the label we know: by the number they once showed
}
// Nobody woke up after our call: no use sending the text. Call the next one instead, six times at most
template <class X> void Node::unanswered(X& x, uint32_t not1, uint32_t not2) {
  if (!x.called) return; for (Near& y : nears) if (y.number && !y.asleep && y.number != not1 && y.number != not2 && (int32_t)(y.at - x.callAt) > 0) { x.calls = 0; return; }
  if (++x.calls >= 2) { x.calls = 0; return; } silent(x.next); x.called = false;
}
uint8_t Node::modeTo(uint32_t n, int tries) { Near* x = n == ANYONE ? nullptr : nearOf(n); return x && t() - x->at < 120000 && x->rssi > -112 && tries % 3 != 2 ? M_FAR : M_LONG; }
uint32_t Node::nextHop(uint32_t dest, uint32_t not1, uint32_t not2, int tries, bool& known) {
  uint32_t now = t(); known = true; Near* d = nearOf(dest); if (d && not1 && now - d->at < (d->asleep ? 6 * 3600000u : 600000u) && d->missed < 2) return dest;       // we hear them ourselves
  if (tries % 3 != 2) for (Path& r : paths) if (r.dest == dest && now - r.at < 900000 && r.via != not1 && r.via != not2 && nearOf(r.via) && nearOf(r.via)->missed < 2 && !ghost(nearOf(r.via))) return r.via;
  known = false; bool awake = false; for (Near& x : nears) awake |= x.number && x.missed < 2 && x.number != not1 && x.number != not2 && x.number != dest && !x.asleep && now - x.at < 170000; if (awake && tries % 3 != 1) return ANYONE;      // nobody took it on: next call one who sleeps
  Near* a[24]; int k = 0; for (int last = 0; last < 2 && !k; last++) for (Near& x : nears) if (ghost(&x) == last && x.number && (!awake || x.asleep) && x.number != not1 && x.number != not2 && (not1 || x.number != dest) && x.missed < 4 && now - x.at < 6 * 3600000u) a[k++] = &x;      // all asleep: call them one by one
  if (!k) return ANYONE; known = true; return a[turn++ % k]->number;
}
Node::Seen* Node::seenId(uint32_t from, uint32_t to, uint16_t s, uint8_t ty, bool make) {
  for (Seen& x : seenM) if (x.from == from && x.seq == s && x.type == ty && x.to == to) return &x; if (!make) return nullptr;
  Seen& x = seenM[seenMN]; seenMN = (seenMN + 1) & 31; x = Seen(); x.from = from; x.to = to; x.seq = s; x.type = ty; x.at = t(); return &x;
}
// An answer was heard: what "from" sent to "to" has arrived. Nobody has to carry it any further.
void Node::arrivedAt(uint32_t from, uint32_t to, uint16_t s, uint16_t dev, bool sealed) {
  for (Seen& x : seenM) if (x.from == from && x.to == to && x.seq == s && x.type != ACK) { x.done = true; x.dev = dev; x.sealed = sealed; }
  for (Pass& x : pass) if (x.used && x.from == from && x.to == to && x.seq == s) x.used = false;
}
void Node::sendBack(Back b) {
  bool known; b.next = direct(b.to, 600000) ? b.to : nextHop(b.to, b.from, 0, 0, known); if (nBack == 8 || b.hops > MAX_HOPS) return; if (b.how == M_FAST) b.how = M_FAR;
  for (int i = 0; i < nBack; i++) if (back[i].to == b.to && back[i].from == b.from && back[i].seq == b.seq) return; back[nBack++] = b;
}
void Node::meshIn(const uint8_t* p, size_t n, int rssi, uint8_t how) {
  if (n < MESH_HEAD) return; bool sealed = p[2] >> 4 == SEALED; Type ty = Type(p[HEAD] >> 4); if (sealed && ty == HELLO) ty = KEY; uint8_t hops = p[HEAD] & 15; uint32_t wTo = g24(p + 3), wFrom = g24(p + 6), to = fromWire(wTo), from = fromWire(wFrom), by = fromWire(g24(p + HEAD + 1)), next = fromWire(g24(p + HEAD + 4)), now = t(); uint16_t dev = g16(p + 9), s = g16(p + 11);
  if (!from || from == ANYONE || !by || by == ANYONE || by == number || hops > MAX_HOPS) return; const uint8_t* b = p + MESH_HEAD; size_t l = n - MESH_HEAD;
  if (ty != TEXT && ty != ACK && ty != REQUEST && ty != ACCEPT && ty != REMOVE && ty != STOP && ty != POSITION && ty != KEY) return; if (l > TEXT_LEN + SEAL || (ty == ACK && l)) return;
  heardFrom(by, rssi, p[13], false);
  if (from == number && (sealed || dev == device) && ty != ACK) {                         // our own, passed on by someone: now it needs time to reach the end
    if (ty != POSITION) { uint8_t far = 3; for (Path& r : paths) if (r.dest == to) far = r.hops + 1; for (Out& o : out) if (o.used && o.to == to && o.seq == s) { o.carried = true; uint32_t w = now + 14000 + 9000u * far + hal.rnd() % 5000; if ((int32_t)(w - o.at) > 0) o.at = w; if (lastOut == &o - out) lastWait = w - now; } }
    return;
  }
  if (from != by) { learn(from, by, hops); if (wFrom > NUMBER_MAX) if (Contact* c = find(from)) c->came = wFrom; }
  if (ty == ACK) {
    arrivedAt(to, from, s, dev, sealed); if (to != number && ((next != number && next != ANYONE) || !relay)) return;
    if (to != number) { Seen* e = seenId(from, to, s, ACK, true); if (e->passedAt && now - e->passedAt < 8000) return; e->passedAt = mark(now); Back k = {to, from, 0, s, (uint8_t)(hops + 1), how, sealed, dev, wTo, wFrom}; sendBack(k); return; }
  }
  bool forMe = to == number; if (ty == POSITION) for (int i = 0, k = listed(b, l); i < k; i++) forMe |= fromWire(g24(b + 2 + 3 * i)) == number;
  Seen* e = ty == ACK ? nullptr : seenId(from, to, s, ty, false); bool fresh = !e; if (ty != ACK && !e) e = seenId(from, to, s, ty, true);
  if (forMe && !(ty == POSITION && !fresh)) {                                 // for us: open it as if it had come directly
    uint8_t q[HEAD + TEXT_LEN + SEAL]; memcpy(q, p, HEAD); q[2] = (p[2] & 0xF0) | (ty == KEY ? HELLO : ty); memcpy(q + HEAD, b, l); if (from == by) q[13] = p[13]; else q[13] = 255;
    viaNow = from == by ? 0 : by; hopsNow = hops; received(q, HEAD + l, rssi, how); viaNow = 0;
  }
  if (to == number || !relay || !ready() || hops + 1 > MAX_HOPS) return;
  if (e->done) { if (ty != POSITION && (next == number || next == ANYONE)) { Back k = {from, to, 0, s, 1, how, e->sealed, e->dev, wFrom, wTo}; sendBack(k); } return; }     // we know that it arrived: tell them again
  bool mine = next == number;
  for (Pass& x : pass) if (x.used && x.from == from && x.to == to && x.seq == s && x.type == ty) {
    if (hops > x.hops) {                                                      // somebody else has passed it on
      if (ty == POSITION ? ++x.others >= 2 : x.next != ANYONE && by == x.next) { x.used = false; return; }
      if (ty != POSITION) { x.at = now + 28000 + hal.rnd() % 12000; if (++x.others > 3) x.used = false; }       // step in later if no answer comes past
      if (lastPass == &x - pass) lastWait = x.at - now;
    } else if (mine && !x.tries) x.at = now + 200;
    return;
  }
  if (ty == POSITION) { if (!fresh) return; bool needed = false; for (int i = 0, k = listed(b, l); i < k; i++) { uint32_t w = fromWire(g24(b + 2 + 3 * i)); needed |= w != number && w != by; } if (!needed) return; for (Pass& x : pass) if (x.used && x.type == POSITION && x.from == from) x.used = false; }
  else if (!mine && next != ANYONE) return;
  if (e->passedAt && now - e->passedAt < 15000) return;                       // done a moment ago
  Pass* x = nullptr; for (Pass& q : pass) if (!q.used) x = &q; if (!x) for (Pass& q : pass) if (q.type == POSITION) x = &q; if (!x) return;
  x->used = true; x->called = false; x->type = ty; x->from = from; x->to = to; x->sealed = sealed; x->wTo = wTo; x->wFrom = wFrom; x->before = by; x->next = ANYONE; x->dev = dev; x->seq = s; x->hops = hops + 1; x->tries = x->others = x->calls = 0; x->how = how; x->n = l; memcpy(x->d, b, l);
  bool known; if (ty != POSITION) x->next = nextHop(to, by, from, 0, known); else known = false;
  // The one who was asked goes first. Otherwise those with a known path, then those far from the last sender, because they reach furthest
  x->at = now + (mine ? 200 : (how == M_LONG ? 3000u : 700u) * (hal.rnd() % 3 + (known ? 0 : 1) + (rssi > -95 ? 1 : 0)) + hal.rnd() % 400);
}
size_t Node::passPacket(uint8_t* o, Pass& x, uint32_t now) {
  if (Seen* e = seenId(x.from, x.to, x.seq, x.type, true)) { if (e->done) { x.used = false; return 0; } e->passedAt = mark(now); }
  if (!x.called && x.tries && !x.others) silent(x.next);
  unanswered(x, x.before, x.from); bool known = false; if (!x.called) x.next = x.type == POSITION ? ANYONE : nextHop(x.to, x.before, x.from, x.tries, known);
  if (!x.called && mustCall(x.next)) { x.called = true; x.callAt = now; x.at = now + 9000; lastPass = &x - pass; lastWait = 6500; return callNear(o, x.next); }
  known = x.next != ANYONE; x.called = false; size_t n = rawMesh(o, x.sealed, x.type, x.hops, x.wTo, x.wFrom, x.dev, x.seq, x.next); memcpy(o + n, x.d, x.n); n += x.n;
  mode = x.type == POSITION ? x.how : modeTo(x.next, x.tries); twice = x.type != POSITION && mode == M_LONG && n <= (size_t)MAX_CODED; answer = x.type != POSITION; x.tries++; sentPackets++; passedOn++;
  if (x.type == POSITION || x.tries >= 4) { x.used = false; return n; }
  uint32_t w = (mode == M_LONG ? 5500 + 33 * (uint32_t)n : 1500) + (known ? 3000 : 15000) + hal.rnd() % 4000; x.at = now + w; lastPass = &x - pass; lastWait = w; return n;
}

// Standby
// A call after a burst on the spare channel hops over fixed channels. The agreed one is never among them, so one blocked channel cannot stop both ways in.
// The same for a whole day, so that friends who missed our last times awake still know it. Another one the next day, in case this one is busy where we are.
int Node::wakeChannel(const uint8_t* tag, uint32_t real, uint32_t day) {
  int h = homeChannel(real), ch; bool bad; uint32_t x = day ^ g24(tag) ^ (uint32_t)g24(tag + 3) << 8;
  do { x = (x ^ x >> 15) * 0x2C1B3C6Du; x = (x ^ x >> 12) * 0x297A2D39u + 1; x ^= x >> 15; ch = x % WAKE_CHANNELS; bad = ch == h; for (int k = 0; k < 5; k++) bad |= ch == (h + 25 + 7 * k) % WAKE_CHANNELS; } while (bad); return ch;
}
void Node::newWakeChannel() { wakeDay = hal.radioTime() / 86400; wakeCh = wakeChannel(tag, number, wakeDay); }
// Not heard since we were switched on: a friend's channel can be worked out from the key for their labels
int Node::wakeOf(const Contact* c) { return c->wakeCh < WAKE_CHANNELS ? c->wakeCh : c->k.ready && c->k.tagged ? wakeChannel(c->k.tag, c->real, hal.radioTime() / 86400) : 255; }
// ---------------------------------------------------------------- range test
bool Node::trialStart(uint32_t n, bool seek) { Contact* c = find(n); if (!c || c->state != FRIENDS || !c->k.ready) return false; trial = Trial(); trial.find = seek; if (!seek) nDots = 0; trial.who = n; trial.startAt = trial.at = t(); if (c->asleep || !c->heard || t() - c->heardAt > 170000) { queue(KEY, n); trial.at = t() + 12000; } used(); touch(false); return true; }      // asleep: wake them first
void Node::trialStop() { trial.who = 0; trial.wait = false; touch(false); }
void Node::trialDone(bool ok, int rssi) {
  if (trial.find) { trial.wait = false; trial.last = ok; if (ok) { trial.row = 0; if (rssi > -70) trial.soft = true; else if (rssi < -105) trial.soft = false; } else { if (trial.row < 255) trial.row++; if (trial.row > 1) trial.soft = false; } touch(false); return; }
  trial.wait = false; trial.last = ok; if (ok) { trial.got[trial.longer]++; trial.rssi = rssi; trial.row = 0; } else if (trial.row < 255) trial.row++; hal.tried(!trial.longer, ok, rssi); touch(false); if (!fix.ok) return;
  Dot* d = nDots ? &dots[nDots - 1] : nullptr; Fix f; if (d) { f.lat = d->lat; f.lon = d->lon; } if (!d || metres(f, fix) > 25) { if (nDots == 150) { for (int i = 0; i < 75; i++) dots[i] = dots[i * 2 + 1]; nDots = 75; } d = &dots[nDots++]; *d = {fix.lat, fix.lon, 0, 0}; }
  uint8_t& r = trial.longer ? d->lng : d->far; if (r < 2) r = ok ? 2 : 1;
}
bool Node::restful(uint32_t after) {
  uint32_t now = t(); bool busy = trial.who || talking != SILENT || talkFrom || nAck || nBack || relay == 2 || sharingWith() || fastOn || gotFor || clipState == CALLING || clipState == SENDING_FAST || clipState == SENDING_FAR;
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
bool Node::wakesMe(const uint8_t* p, size_t n, uint32_t sentAt) {
  if (sentAt && sentAt / LABEL_SECONDS != period()) { atTime = sentAt; bool yes = wakesMe(p, n); atTime = 0; if (yes) return true; }
  if (n < HEAD || p[0] != 'M' || p[1] != 'z' || (p[2] & 15) != WAKE) return false; uint32_t to = g24(p + 3), from = fromWire(g24(p + 6)); bool sealed = p[2] >> 4 == SEALED;
  if (fromWire(to) != number) return false;
  if (sealed) { uint8_t x[MAX_PACKET]; size_t l = n - HEAD;      // room for whatever comes in: a forged call may be longer than ours
    uint32_t ctr = (uint32_t)g16(p + 9) << 16 | g16(p + 11); if (g24(p + 6) <= NUMBER_MAX) if (uint32_t w = opener(from, [&](uint32_t who) { size_t j = n - HEAD; return unseal(WAKE, who, ctr, p + HEAD, j, x); })) from = w; Contact* c = find(from); return c && c->state != NONE && (!c->wakeCtr || (int32_t)(ctr - c->wakeCtr) > 0) && unseal(WAKE, from, ctr, p + HEAD, l, x) && !l; }
  if (p[2] >> 4 != OPEN) return false;
  uint32_t now = t(); if (strangerAt && now - strangerAt >= 600000) strangers = 0;
  if (strangerAt && now - strangerAt < (relay && strangers < 8 && (nearOf(from) || to > NUMBER_MAX) ? 30000u : 600000u)) return false; strangerAt = now; if (strangers < 8) strangers++; return true;   // someone new, at most every 10 minutes. A neighbour who has something to pass on a little more often: they know our label
}

// Saved state: a small header, contacts, then messages. Kept field by field so later versions can still read it.
struct SavedContact { uint32_t number; uint16_t device; uint8_t state, renamed, unread; char name[NAME_LEN + 1]; };        // up to software 12, without keys
struct SavedFriend { SavedContact c; uint8_t flags, root[32], pub[32], print[16], tag[16]; uint32_t code, real; };          // up to software 14 without real
struct SavedHead { uint32_t magic, number; uint16_t nC, nM; char name[NAME_LEN + 1]; uint8_t visible, picked; };
struct SavedKeys { uint32_t limit; uint8_t tag[16]; };
static constexpr uint32_t MAGIC = 0x317A4D53, MAGIC2 = 0x327A4D53, MAGIC3 = 0x337A4D53;
void Node::store() {
  dirty = false; if ((int32_t)(seqLimit - seq) < 2048) seqLimit = seq + 4096; size_t sz = sizeof(SavedHead) + sizeof(SavedKeys) + nContacts * sizeof(SavedFriend) + nMessages * sizeof(Message);
  uint8_t* buf = (uint8_t*)calloc(1, sz); if (!buf) { dirty = true; dirtyAt = hal.ms(); return; }
  SavedHead h; memset(&h, 0, sizeof h); h.magic = MAGIC3; h.number = number; h.nC = nContacts; h.nM = nMessages; memcpy(h.name, name, sizeof name); h.visible = visible | relay << 1 | 8 | rightHand << 4 | clipMode << 5 | volume << 6; h.picked = picked; memcpy(buf, &h, sizeof h);
  uint8_t* q = buf + sizeof h; SavedKeys w; w.limit = seqLimit; memcpy(w.tag, tag, 16); memcpy(q, &w, sizeof w); q += sizeof w;
  for (int i = 0; i < nContacts; i++, q += sizeof(SavedFriend)) {
    SavedFriend f; memset(&f, 0, sizeof f); SavedContact& s = f.c; Contact& c = contacts[i]; Keys& k = c.k; s.number = c.number; s.device = c.device; s.state = c.state; s.renamed = c.renamed; s.unread = c.unread; memcpy(s.name, c.name, sizeof s.name);
    f.flags = k.made | k.printed << 1 | k.ready << 2 | k.tagged << 3 | k.knowsMe << 4 | k.checked << 5 | k.again << 6; memcpy(f.root, k.root, 32); memcpy(f.pub, k.pub, 32); memcpy(f.print, k.print, 16); memcpy(f.tag, k.tag, 16); f.code = k.code; f.real = c.real; memcpy(q, &f, sizeof f);
  }
  memcpy(q, messages, nMessages * sizeof(Message)); hal.save(buf, sz); free(buf);
}
void Node::restore() {
  size_t max = sizeof(SavedHead) + sizeof(SavedKeys) + MAX_CONTACTS * sizeof(SavedFriend) + MAX_MESSAGES * sizeof(Message); uint8_t* buf = (uint8_t*)malloc(max); if (!buf) return;
  size_t n = hal.load(buf, max); SavedHead h; if (n >= sizeof h) memcpy(&h, buf, sizeof h); else h.magic = 0; bool old = h.magic == MAGIC; size_t one = old ? sizeof(SavedContact) : h.magic == MAGIC2 ? sizeof(SavedFriend) - 4 : sizeof(SavedFriend), extra = old ? 0 : sizeof(SavedKeys);
  if ((old || h.magic == MAGIC2 || h.magic == MAGIC3) && h.nC <= MAX_CONTACTS && h.nM <= MAX_MESSAGES && n == sizeof h + extra + h.nC * one + h.nM * sizeof(Message)) {
    number = h.number; memcpy(name, h.name, sizeof name); name[NAME_LEN] = 0; visible = h.visible & 1; picked = h.picked == 1; relay = h.visible & 8 ? h.visible >> 1 & 3 : 1; if (relay > 2) relay = 1; rightHand = h.visible & 16; clipMode = h.visible >> 5 & 1; volume = (h.visible >> 6) % 3; nContacts = h.nC; nMessages = h.nM; uint8_t* q = buf + sizeof h;
    if (old) random(tag, 16); else { SavedKeys w; memcpy(&w, q, sizeof w); seqLimit = w.limit; memcpy(tag, w.tag, 16); q += sizeof w; }
    for (int i = 0; i < nContacts; i++, q += one) {
      SavedFriend f; memset(&f, 0, sizeof f); memcpy(&f, q, one); SavedContact& s = f.c; Contact& c = contacts[i]; c = Contact(); c.number = s.number; c.real = h.magic == MAGIC3 ? f.real : s.number; c.device = s.device; c.state = Friend(s.state); c.renamed = s.renamed; c.unread = s.unread; memcpy(c.name, s.name, sizeof c.name); c.name[NAME_LEN] = 0;
      if (old) { if (c.state == FRIENDS || c.state == ASKED) { newKeys(c); c.state = ASKED; } else if (c.state == ASKS_ME) c.state = NONE; continue; }          // friends from before the encryption: both sides ask again by themselves
      Keys& k = c.k; k.made = f.flags & 1; k.printed = f.flags & 2; k.ready = f.flags & 4; k.tagged = f.flags & 8; k.knowsMe = f.flags & 16; k.checked = f.flags & 32; k.again = f.flags & 64; memcpy(k.root, f.root, 32); memcpy(k.pub, f.pub, 32); memcpy(k.print, f.print, 16); memcpy(k.tag, f.tag, 16); k.code = f.code;
    }
    for (int i = 0; i < nMessages; i++, q += sizeof(Message)) memcpy(&messages[i], q, sizeof(Message));
  }
  free(buf);
}
}  // namespace msg
