// Encryption and changing labels: the part of Node between the packets it makes and what goes out on the air.
//
// Becoming friends: the one who asks sends a fingerprint of a fresh public key, the other answers with theirs, then the first key itself follows. Nobody in
// between can pick a key that fits after the fact, so six digits are enough to compare. Every friendship has keys of its own; the private halves are erased.
// Sealing: AES-256. The check value is made first, over the contents and who/to/number/quarter hour, and is also the start value for the encryption. So nothing
// can go wrong when the same packet goes out twice. Live speech has its own start values and a check for every 0.16 s, so that damaged packets stay useful.
// Labels: instead of its number a Hail puts a label on the air that changes every quarter of an hour. Only friends can work out whose it is.
#include "node.h"
#include "secret.h"
#include <string.h>
namespace msg {
using namespace secret;
static constexpr size_t HEAD = 14, MESH_HEAD = 21;
static void p24(uint8_t* o, uint32_t v) { o[0] = v; o[1] = v >> 8; o[2] = v >> 16; }
static uint32_t g24(const uint8_t* o) { return o[0] | o[1] << 8 | (uint32_t)o[2] << 16; }
static void w32(uint8_t* o, uint32_t v) { for (int i = 0; i < 4; i++) o[i] = v >> 8 * i; }
static size_t tagLen(Type ty) { return ty == ACK ? 0 : ty == WAKE ? 4 : TAG; }
static void sub(uint8_t* key, const uint8_t* root, char what, uint32_t from, uint32_t to) { uint8_t b[7] = {(uint8_t)what}; p24(b + 1, from); p24(b + 4, to); Sha().add("Hail 915 key", 12).add(root, 32).add(b, 7).end(key); }

void Node::stir(const void* p, size_t n) { Sha().add(pool, 32).add(p, n).end(pool); }
void Node::random(uint8_t* o, size_t n) {
  while (n) { uint32_t r[9]; for (int i = 0; i < 8; i++) r[i] = hal.rnd(); r[8] = hal.ms(); stir(r, sizeof r); uint8_t x[32]; Sha().add("out", 3).add(pool, 32).end(x); size_t k = n < 32 ? n : 32; memcpy(o, x, k); o += k; n -= k; stir("next", 4); }
}

// ---- keys
uint32_t Node::realOf(uint32_t n) { if (n == number || n > NUMBER_MAX) return n; for (Gone& g : gone) if (g.number == n && !find(n)) return g.real; Contact* c = find(n); return c ? c->real : n; }
// Several people can have the same number. Who sent an open packet? For a request and its answer the fingerprint of the key tells. 0: nobody we know, or someone new
uint32_t Node::whichOne(uint32_t real, Type ty, const uint8_t* b, size_t l) {
  uint8_t f[16]; if (ty == REQUEST) { if (l < 16) return 0; memcpy(f, b, 16); } else { if (l < 33) return 0; print(f, b + 1); } Contact* other = nullptr;
  for (int i = 0; i < nContacts; i++) { Contact& c = contacts[i]; if (c.real != real) continue; if (c.k.printed && same(f, c.k.print, 16)) return c.number; if (ty == REQUEST ? c.state != FRIENDS : c.state == ASKED && !c.k.printed) other = &c; }
  return other ? other->number : 0;
}
Keys* Node::keysOf(uint32_t n, bool removed) { if (n > NUMBER_MAX) return nullptr; if (removed) for (Gone& g : gone) if (g.number == n) return &g.k; Contact* c = find(n); return c ? &c->k : nullptr; }
void Node::newKeys(Contact& c) { c.k = Keys(); random(c.k.root, 32); publicKey(c.k.pub, c.k.root); c.k.made = true; c.posKeyId = 0; c.posCtr = c.talkCtr = c.callCtr = c.wakeCtr = 0; }
void Node::print(uint8_t* o16, const uint8_t* pub) { uint8_t h[32]; Sha().add("Hail 915 print", 14).add(pub, 32).end(h); memcpy(o16, h, 16); }
bool Node::agree(Contact& c, const uint8_t* pub) {
  Keys& k = c.k; if (!k.made || k.ready) return false; uint8_t s[32], any = 0; x25519(s, k.root, pub); for (uint8_t v : s) any |= v; if (!any || same(pub, k.pub, 32)) return false;
  bool first = memcmp(k.pub, pub, 32) < 0; Sha().add("Hail 915 friends", 16).add(s, 32).add(first ? k.pub : pub, 32).add(first ? pub : k.pub, 32).end(k.root); memset(s, 0, 32);
  uint8_t h[32]; Sha().add("Hail 915 code", 13).add(k.root, 32).end(h); k.code = (h[0] | h[1] << 8 | h[2] << 16 | (uint32_t)h[3] << 24) % 1000000; k.ready = true; k.checked = false; return true;
}
void Node::befriend_(Node& a, Node& b) {
  Contact *c = a.make(b.number), *d = b.make(a.number); a.newKeys(*c); b.newKeys(*d); uint8_t p[32]; memcpy(p, c->k.pub, 32); a.agree(*c, d->k.pub); b.agree(*d, p);
  memcpy(c->k.tag, b.tag, 16); memcpy(d->k.tag, a.tag, 16); c->k.tagged = d->k.tagged = c->k.knowsMe = d->k.knowsMe = true; c->state = d->state = FRIENDS;
}
void Node::newPosKey() { random(posKey, 16); do posKeyId = hal.rnd(); while (!posKeyId); for (int i = 0; i < nContacts; i++) contacts[i].hasMine = false; wrapFast = sharingWith(); }

// ---- labels
uint32_t Node::period() { return (atTime ? atTime : hal.radioTime()) / LABEL_SECONDS; }
void Labels::update(const uint8_t* tag, uint32_t p) {
  if (ok && per == p) return; ok = true; per = p; uint8_t key[32] = {0}, h[16] = {'l', 'a', 'b', 'e', 'l'}, o[16]; memcpy(key, tag, 16);
  for (int i = 0; i < 3; i++) { w32(h + 8, p - 1 + i); cmac(key, h, nullptr, 0, o); v[i] = NUMBER_MAX + 1 + (o[0] | o[1] << 8 | o[2] << 16 | (uint32_t)o[3] << 24) % (ANYONE - NUMBER_MAX - 1); }
}
uint32_t Node::label() { mine.update(tag, period()); return mine.v[1]; }
uint32_t Node::toWire(uint32_t n, bool removed) {
  if (n == number) return label(); Keys* k = keysOf(n, removed); if (!k || !k->ready || !k->tagged) return realOf(n); Contact* c = find(n);
  if (c && k == &c->k) { c->labels.update(k->tag, period()); return c->labels.v[1]; } Labels l; l.update(k->tag, period()); return l.v[1];
}
uint32_t Node::fromWire(uint32_t v) {
  if (v <= NUMBER_MAX || v == ANYONE) return v; for (uint32_t x : nightLabel) if (x == v) return number;      // a neighbour may only know the label we had when we said good night, or missed that and knows an earlier one
  uint32_t p = period(); mine.update(tag, p); for (uint32_t x : mine.v) if (x == v) return number;
  for (int i = 0; i < nContacts; i++) { Contact& c = contacts[i]; if (!c.k.ready || !c.k.tagged) continue; c.labels.update(c.k.tag, p); for (uint32_t x : c.labels.v) if (x == v) return c.number; }
  for (Gone& g : gone) if (g.number && g.k.tagged) { Labels l; l.update(g.k.tag, p); for (uint32_t x : l.v) if (x == v) return g.number; } return v;
}
// For packets that others carry: the label under which something last came from this friend, because that is the one they know a way for. It is good for one more quarter hour.
uint32_t Node::farLabel(uint32_t n) {
  Contact* c = find(n); uint32_t now = toWire(n); if (!c || !c->came || now <= NUMBER_MAX) return now; if (c->came == c->labels.v[1] || (c->came == c->labels.v[0] && hal.radioTime() % LABEL_SECONDS < LABEL_SECONDS - 120)) return c->came; return now;
}
void Node::names(uint32_t o[4]) { label(); o[0] = number; for (int i = 0; i < 3; i++) o[i + 1] = mine.v[i]; }
uint32_t Node::meFor(uint32_t to, bool removed) { Keys* k = keysOf(to, removed); return to > NUMBER_MAX || (k && k->ready && k->knowsMe) ? label() : number; }

// ---- sealing
static void top(uint8_t* h, uint8_t ty, uint32_t from, uint32_t to, uint32_t ctr, uint32_t per, uint8_t l) { h[0] = ty; p24(h + 1, from); p24(h + 4, to); w32(h + 7, ctr); w32(h + 11, per); h[15] = l; }
static void sealWith(const uint8_t* root, Type ty, uint32_t from, uint32_t to, uint32_t ctr, uint32_t per, uint8_t* b, size_t l) {
  uint8_t mk[32], ek[32], h[16], tag[16], iv[12] = {0}; sub(mk, root, 'm', from, to); sub(ek, root, 'e', from, to); top(h, ty, from, to, ctr, per, l); cmac(mk, h, b, l, tag);
  size_t k = tagLen(ty); memcpy(iv, tag, k); w32(iv + 8, ctr); stream(ek, iv, b, l); memcpy(b + l, tag, k);
}
static bool openWith(const uint8_t* root, Type ty, uint32_t from, uint32_t to, uint32_t ctr, uint32_t per, const uint8_t* b, size_t l, uint8_t* out) {      // l without the check value
  uint8_t mk[32], ek[32], h[16], tag[16], iv[12] = {0}; sub(mk, root, 'm', from, to); sub(ek, root, 'e', from, to); size_t k = tagLen(ty); memcpy(iv, b + l, k); w32(iv + 8, ctr);
  static const int8_t when[3] = {0, -1, 1}; memcpy(out, b, l); stream(ek, iv, out, l); for (int8_t w : when) { top(h, ty, from, to, ctr, per + w, l); cmac(mk, h, out, l, tag); if (same(tag, b + l, k)) return true; } return false;
}
// An answer has to stay as short as it was, at the edge of the range every byte counts. Its check value sits where the device number would be: 1 in 65536 for a guess
static void ackWith(uint8_t* o2, const uint8_t* root, uint32_t from, uint32_t to, uint32_t ctr) { uint8_t mk[32], h[16], t[16]; sub(mk, root, 'a', from, to); top(h, ACK, from, to, ctr, 0, 0); cmac(mk, h, nullptr, 0, t); memcpy(o2, t, 2); }
static void posRoot(uint8_t* r, const uint8_t* key) { Sha().add("Hail 915 position", 17).add(key, 16).end(r); }

// Everything Node makes leaves through here: sealed when it is for a friend, and with labels instead of numbers.
size_t Node::wire(uint8_t* o, size_t n) {
  if (!n || o[2] >> 4 != PLAIN) return n; uint8_t nib = o[2] & 15; bool mesh = nib == MESH; size_t at = mesh ? MESH_HEAD : HEAD; uint32_t to = g24(o + 3), ctr = full(o[11] | o[12] << 8); uint8_t raw = mesh ? o[HEAD] >> 4 : nib;
  Type ty = raw == HELLO && to != ANYONE ? KEY : Type(raw); Keys* k = keysOf(to, ty == REMOVE); bool has = k && k->ready, sealed = false; uint32_t me = number, real = realOf(to);
  switch (ty) {
    case TEXT: case STOP: case VOICE_ON: case VOICE: case VOICE_GOT: case KEY: if (!has) return 0; sealed = true; break;
    case REMOVE: case WAKE: sealed = has; break;
    case ACK: sealed = has && replySealed; break;
    case POSITION: sealed = true; break;
    default: break;
  }
  answerSealed = sealed && answer && ty != ACK; if (answerSealed) ackWith(answerTag, k->root, real, number, ctr);
  if (ty == ACK) { if (sealed) ackWith(o + 9, k->root, number, real, (uint32_t)replyDev << 16 | o[11] | o[12] << 8); }
  else if (ty == POSITION) { uint8_t r[32]; posRoot(r, posKey); sealWith(r, ty, number, ANYONE, ctr, period(), o + n - POS_LEN, POS_LEN); n += TAG; }
  else if (sealed) {
    uint32_t p = period(); if (wiring && (!wiring->wTo || !(p == wiring->per || (p == wiring->per + 1 && hal.radioTime() % LABEL_SECONDS < LABEL_SECONDS - 120)))) { wiring->per = p; wiring->wFrom = meFor(to, ty == REMOVE); wiring->wTo = ty == REMOVE ? toWire(to, true) : farLabel(to); }
    sealWith(k->root, ty, number, real, ctr, wiring ? wiring->per : p, o + at, n - at); n += tagLen(ty);
  }
  if (sealed) { if (ty != ACK) { o[9] = ctr >> 16; o[10] = ctr >> 24; } me = wiring ? wiring->wFrom : meFor(to, ty == REMOVE); p24(o + 3, wiring ? wiring->wTo : toWire(to, ty == REMOVE)); }
  else p24(o + 3, real);
  if (!sealed && (ty == WHO || ty == SLEEPING || ((ty == WAKE || ty == ACK) && to > NUMBER_MAX))) me = label();
  if (ty == SLEEPING) { nightLabel[0] = label(); Labels l; l.update(tag, period() - 1); nightLabel[1] = l.v[1]; nightLabel[2] = l.v[0]; }
  if (ty == ACK) { p24(o + 3, replyTo); me = replyFrom; }        // the same names as in the packet we answer: whoever carried it knows the way back
  p24(o + 6, me); if (mesh) { p24(o + HEAD + 1, me); p24(o + HEAD + 4, toWire(g24(o + HEAD + 4))); }
  o[2] = (sealed ? SEALED : OPEN) << 4 | nib; return n;
}
bool Node::unseal(Type ty, uint32_t from, uint32_t ctr, const uint8_t* b, size_t& l, uint8_t* out) {
  size_t k = tagLen(ty); if (l < k || l > (size_t)MAX_PACKET) return false; l -= k;
  if (ty == ACK) { for (int old = 0; old < 2; old++) if (Keys* q = keysOf(from, old)) if (q->ready) { uint8_t t[2]; ackWith(t, q->root, realOf(from), number, full(ctr)); if (t[0] == (uint8_t)(ctr >> 16) && t[1] == ctr >> 24 && !l) return true; } return false; }
  Keys* q = keysOf(from); if (!q || !q->ready) return false;
  return openWith(q->root, ty, realOf(from), number, ctr, period(), b, l, out);
}
bool Node::openPosition(const uint8_t* key, uint32_t from, uint32_t ctr, const uint8_t* b, size_t l, uint8_t* out) { uint8_t r[32]; posRoot(r, key); return openWith(r, POSITION, realOf(from), ANYONE, ctr, period(), b + l - TAG - POS_LEN, POS_LEN, out); }
// The key for a position, for one friend. The same both ways. No check value of its own: the position behind it would not open.
void Node::wrap(uint8_t* o, const uint8_t* key, uint32_t from, uint32_t to, uint32_t ctr) {
  Keys* k = keysOf(from == number ? to : from); if (!k || !k->ready) { memset(o, 0, 16); return; } uint8_t w[32], h[16], x[16]; from = realOf(from); to = realOf(to); sub(w, k->root, 'p', from, to); top(h, POSITION, from, to, ctr, 0, 0); cmac(w, h, nullptr, 0, x); for (int i = 0; i < 16; i++) o[i] = key[i] ^ x[i];
}
void Node::sealTag(uint8_t* o, Contact& c) { memcpy(o, tag, 16); sealWith(c.k.root, ACCEPT, number, c.real, 0, 1, o, 16); }
bool Node::openTag(const uint8_t* b, Contact& c) { uint8_t x[16]; if (!openWith(c.k.root, ACCEPT, c.real, number, 0, 1, b, 16, x)) return false; memcpy(c.k.tag, x, 16); c.k.tagged = true; c.labels.ok = false; return true; }

// ---- live speech. h: who, to, which talk, flags, time, quarter hour, which piece, how many
static void speechTop(uint8_t* h, uint32_t from, uint32_t to, const uint8_t* p, uint32_t per, uint8_t piece, uint8_t count) { p24(h, from); p24(h + 3, to); h[6] = p[9]; h[7] = p[10]; memcpy(h + 8, p + HEAD, 4); h[12] = per; h[13] = per >> 8; h[14] = piece; h[15] = count; }
static void speechIv(uint8_t* iv, const uint8_t* p, uint32_t per) { memset(iv, 0, 12); iv[0] = p[9]; iv[1] = p[10]; memcpy(iv + 2, p + HEAD, 4); w32(iv + 6, per); }
size_t Node::sealSpeech(uint8_t* p, size_t n, uint32_t to) {        // FAR: frames, then an empty byte for each check. CLEAR: frames
  Keys* k = keysOf(to); if (!k || !k->ready) return 0; uint8_t *b = p + HEAD, *d = b + 5; bool clear = b[1] & 1; uint32_t per = period(); size_t l = n - HEAD - 5; p24(p + 3, toWire(to)); p24(p + 6, meFor(to)); to = realOf(to); p[2] = SEALED << 4 | TALK; p[9] = talkSeq >> 8; p[10] = talkSeq >> 16;
  uint8_t ek[32], mk[32], iv[12], h[16], t[16]; sub(ek, k->root, 's', number, to); sub(mk, k->root, 'c', number, to); speechIv(iv, p, per); size_t f = clear ? l : l / 27 * 26 + (l % 27 ? 13 : 0); if (f) stream(ek, iv, d, f);
  if (clear) { speechTop(h, number, to, p, per, 255, b[4]); cmac(mk, h, d, l, t); p[11] = t[0]; p[12] = t[1]; memcpy(d + l, t + 2, 4); return n + 4; }
  speechTop(h, number, to, p, per, 0, 0); cmac(mk, h, nullptr, 0, t); p[11] = t[0]; p[12] = t[1]; b[4] = t[2];
  for (size_t i = 0; i * 26 < f; i++) { size_t m = f - i * 26 < 26 ? 13 : 26; speechTop(h, number, to, p, per, i + 1, 0); cmac(mk, h, d + i * 26, m, t); d[f + i] = t[0]; } return n;
}
// Opens in place. good: which pairs of frames are whole (FAR). Returns the length without check values, or 0
size_t Node::openSpeech(uint8_t* p, size_t n, uint32_t from, uint32_t& good) {
  Keys* k = keysOf(from); if (!k || !k->ready || n < HEAD + 5) return 0; from = realOf(from); uint8_t *b = p + HEAD, *d = b + 5; bool clear = b[1] & 1; size_t l = n - HEAD - 5; uint8_t ek[32], mk[32], iv[12], h[16], t[16]; sub(ek, k->root, 's', from, number); sub(mk, k->root, 'c', from, number);
  if (clear) { if (l < 4) return 0; l -= 4; } else if (l % 27 != 0 && l % 27 != 14) return 0;      // 26 bytes of frames and a check, or 13 and a check: no other length is ours
  static const int8_t when[3] = {0, -1, 1};
  for (int8_t w : when) {
    uint32_t per = period() + w; speechTop(h, from, number, p, per, clear ? 255 : 0, clear ? b[4] : 0); cmac(mk, h, d, clear ? l : 0, t); uint8_t is[6] = {p[11], p[12]}; if (clear) memcpy(is + 2, d + l, 4); else is[2] = b[4]; if (!same(is, t, clear ? 6 : 3)) continue;
    size_t f = clear ? l : l / 27 * 26 + (l % 27 ? 13 : 0); good = 0;
    if (!clear) for (size_t i = 0; i * 26 < f; i++) { size_t m = f - i * 26 < 26 ? 13 : 26; speechTop(h, from, number, p, per, i + 1, 0); cmac(mk, h, d + i * 26, m, t); if (t[0] == d[f + i]) good |= 1u << i; }
    speechIv(iv, p, per); stream(ek, iv, d, f); return HEAD + 5 + f;
  }
  return 0;
}
}
