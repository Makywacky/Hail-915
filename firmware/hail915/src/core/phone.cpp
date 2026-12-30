#include "phone.h"
namespace msg {
static uint32_t sum(const uint8_t* p, size_t n, uint32_t h = 2166136261u) { while (n--) h = (h ^ *p++) * 16777619u; return h ? h : 1; }
static uint32_t print(const Message& m) { uint8_t b[7] = {(uint8_t)m.number, (uint8_t)(m.number >> 8), (uint8_t)(m.number >> 16), (uint8_t)m.seq, (uint8_t)(m.seq >> 8), (uint8_t)m.state, 0}; return sum((const uint8_t*)m.text, strlen(m.text), sum(b, 7)); }

void Phone::feed(const uint8_t* p, size_t n) {
  while (on && n--) {
    in[inN++] = *p++; if (inN < 2) continue; size_t len = in[0] | in[1] << 8;
    if (len < 1 || len + 2 > sizeof in) { inN = 0; hello = false; continue; }           // not ours: wait for a new hello
    if (inN == len + 2) { frame(in + 2, len); inN = 0; }
  }
}
void Phone::frame(const uint8_t* p, size_t n) {
  struct In { const uint8_t* p; size_t n; bool ok = true;
    uint8_t u8() { if (!n) { ok = false; return 0; } n--; return *p++; } uint32_t u32() { uint32_t v = 0; for (int i = 0; i < 4; i++) v |= (uint32_t)u8() << 8 * i; return v; }
    void str(char* o, size_t max) { size_t l = u8(), k = 0; uint8_t cut = 0; for (size_t i = 0; i < l; i++) { char c = u8(); if (k < max) o[k++] = (uint8_t)c >= 32 ? c : ' '; else if (!cut) cut = c; }
      if ((cut & 0xC0) == 0x80) { while (k && ((uint8_t)o[k - 1] & 0xC0) == 0x80) k--; if (k) k--; } o[k] = 0; } } r{p + 1, n - 1};
  uint8_t c = p[0]; if (c == P_HELLO) { uint8_t v = r.u8(); hello = r.ok && v >= 1; nHave = 0; told = false; infoSum = listSum = nearSum = wifiSum = 0; infoAt = listAt = 0; all = true; answers = 0; outN = outAt = 0; warned = notice = false; say(c, hello); return; }
  if (!hello) return;
  char t[TEXT_LEN + 1] = {0}; uint32_t v = 0; bool ok = false; Contact* k;
  switch (c) {
    case P_NAME: r.str(t, NAME_LEN); if ((ok = r.ok && t[0])) me.setName(t); break;
    case P_ADD: v = r.u32(); r.str(t, NAME_LEN); ok = r.ok && me.ready() && me.add(v, t); break;
    case P_ACCEPT: v = r.u32(); ok = r.ok && me.accept(v); break;
    case P_REMOVE: v = r.u32(); if ((ok = r.ok && me.find(v))) me.remove(v); break;
    case P_RENAME: v = r.u32(); r.str(t, NAME_LEN); if ((ok = r.ok && t[0] && me.find(v))) me.rename(v, t); break;
    case P_TEXT: v = r.u32(); r.str(t, TEXT_LEN); ok = r.ok && me.sendText(v, t); break;
    case P_SHARE: v = r.u32(); { uint32_t s = r.u32(); ok = r.ok && me.share(v, s); } break;
    case P_STOP: v = r.u32(); if ((ok = r.ok && (k = me.find(v)))) me.stopSharing(v); break;
    case P_READ: v = r.u32(); if ((ok = r.ok && me.find(v))) me.markRead(v); break;
    case P_LOOK: if ((ok = me.ready())) me.lookNearby(); break;
    case P_VISIBLE: v = r.u8(); if ((ok = r.ok)) { me.visible = v; me.changed++; } break;
    case P_TIME: v = r.u32(); if ((ok = r.ok && v > 1700000000u)) { clock = v; clockAt = hal.ms(); } break;
    case P_PLACE: { Fix f; f.lat = r.u32(); f.lon = r.u32(); f.kmh = r.u8(); if ((ok = r.ok && f.lat >= -900000000 && f.lat <= 900000000)) { f.ok = true; phoneFix = f; phoneFixAt = hal.ms(); } } break;
    case P_RELAY: v = r.u8(); if ((ok = r.ok && v < 3)) me.setRelay(v); break;
    case P_WIFI: v = r.u8(); if ((ok = r.ok && (!v || cardOk))) { wifiAsked = v; if (v && wifi == 2) wifi = 0; wifiSum = 0; } break;
    case P_STAY: ok = true; break;                   // me.used() below does it
    default: break;
  }
  if (c != P_TIME && c != P_PLACE && c != P_READ) me.used();
  say(c, ok);
}
bool Phone::mayStandby(bool busy) {
  if (!open()) return true; uint32_t now = hal.ms();
  if (warned && (busy || me.lastUse() != usedThen)) { warned = false; notice = true; }                 // called off
  if (!warned) { if (!busy && me.restful(restAfter - warnMs)) { warned = notice = true; warnedAt = now; usedThen = me.lastUse(); } return false; }
  return now - warnedAt >= warnMs;
}
size_t Phone::take(uint8_t* to, size_t max) {
  if (!open()) return 0; if (outAt == outN) next();
  size_t n = outN - outAt; if (n > max) n = max; memcpy(to, out + outAt, n); outAt += n; return n;
}
// Makes the next frame, most urgent first. Nothing is queued: what changed meanwhile goes out as it is now.
void Phone::next() {
  outN = outAt = 0; uint32_t now = hal.ms(); auto due = [&](uint32_t at, uint32_t gap) { return !at || now - at >= gap; };
  if (answers) { start(F_ANSWER); u8(answer[0].cmd); u8(answer[0].ok); end(); answers--; memmove(answer, answer + 1, answers * sizeof(Answer)); return; }
  if (notice) { notice = false; uint32_t left = warned && now - warnedAt < warnMs ? (warnMs - (now - warnedAt) + 999) / 1000 : warned; start(F_STANDBY); u8(left); end(); return; }        // seconds until it disconnects, 0 = called off
  if (wifi || wifiSum) {
    start(F_WIFI); u8(wifi); u16(wifiPort); str(wifiKey); str(wifiName); str(wifiPass); u32(cardFree); end(); uint32_t s = sum(out, outN); if (s != wifiSum) { wifiSum = s; return; } outN = 0;
  }
  if (due(infoAt, 500)) {
    infoAt = now | 1; start(F_INFO); u8(PHONE_VERSION); u32(me.number); str(me.name); u8(battery); u8(charging | me.fix.ok << 1 | radioOk << 2 | cardOk << 3 | me.visible << 4 | me.numberClash << 5 | me.relay << 6); u8(satellites); u32(me.fix.lat); u32(me.fix.lon); str(version); end();
    uint32_t s = sum(out, outN); if (s != infoSum) { infoSum = s; return; } outN = 0;
  }
  if (due(listAt, 1000)) {
    listAt = now | 1; start(F_CONTACTS); u8(me.nContacts);
    // ages are rounded, so that a quiet Hail does not keep sending the same list
    auto age = [&](uint32_t at) { uint32_t s = (now - at) / 1000; return s < 60 ? s / 10 * 10 : s < 3600 ? s / 60 * 60 : s / 600 * 600; };
    for (int i = 0; i < me.nContacts; i++) { const Contact& c = me.contacts[i]; u32(c.number); u8(c.state); u8(c.unread); u8((c.lastSeen() != 0) | c.live << 1 | c.sharing << 2 | c.asleep << 3 | c.calling << 4 | c.pos.ok << 5 | (c.hops > 3 ? 3 : c.hops) << 6); u32(c.lastSeen() ? age(c.lastSeen()) : 0); u8(-c.rssi > 255 ? 255 : c.rssi > 0 ? 0 : -c.rssi); u32(c.pos.lat); u32(c.pos.lon); u8(c.pos.kmh); u8(c.pos.battery); u32(c.pos.ok ? age(c.posAt) : 0); u32(c.sharing && c.shareUntil ? (c.shareUntil - now) / 60000 + 1 : 0); str(c.name); }
    end(); uint32_t s = sum(out, outN); if (s != listSum) { listSum = s; return; }
    start(F_NEARBY); u8(me.nNearby); for (int i = 0; i < me.nNearby; i++) { const Nearby& x = me.nearby[i]; u32(x.number); u8(-x.rssi); u32(age(x.at)); str(x.name); } end(); s = sum(out, outN); if (s != nearSum) { nearSum = s; return; } outN = 0;
  }
  if (all || seen != me.changed) {
    for (int i = 0; i < me.nMessages; i++) {
      const Message& m = me.messages[i]; uint32_t p = print(m); bool known = false; for (int k = 0; k < nHave && !known; k++) known = have[k] == p; if (known) continue;
      if (nHave == MAX_MESSAGES) {                    // forget the fingerprints of messages that are gone
        int k = 0; for (int a = 0; a < nHave; a++) { bool still = false; for (int b = 0; b < me.nMessages && !still; b++) still = print(me.messages[b]) == have[a]; if (still) have[k++] = have[a]; } nHave = k; if (nHave == MAX_MESSAGES) nHave--;
      }
      have[nHave++] = p; start(F_MESSAGE); u32(m.number); u16(m.seq); u8(m.state); u32(m.epoch); u8(all); str(m.shown()); end(); return;
    }
    seen = me.changed; all = false; if (!told) { told = true; start(F_SYNCED); end(); return; }
  }
}
}  // namespace msg
