#include "ui.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
using namespace msg;
static constexpr uint16_t BG = rgb(0x121514), CARD = rgb(0x1F2423), CARD2 = rgb(0x2D3432), INK = rgb(0xF2F4F1), DIM = rgb(0xA3ADA8), HOT = rgb(0xFF8348), ONHOT = rgb(0x1E0D04), BLUE = rgb(0x3E9BFF), GOOD = rgb(0x5BD18B), BAD = rgb(0xFF6B62), LAND = rgb(0xE9E6DD);
static const uint16_t FACES[] = {rgb(0xE8B04B), rgb(0x6FB7E9), rgb(0xE58BA4), rgb(0x8FCB7A), rgb(0xB49AE8), rgb(0x5FC7BC), rgb(0xE99267), rgb(0xC9CF6A)};
static const char* const QUICKS[] = {"OK", "Yes", "No", "On my way", "Where are you?", "Wait for me", "I made it", "Heading back", "I need help"}; static constexpr int NQUICK = 9;      // ready-made texts
static constexpr int TOP = 52, BAR = 58, LISTH = H - TOP - BAR;

void Ui::hit(int x, int y, int w, int h, Act a, int32_t arg) {
  int x1 = x + w, y1 = y + h; if (x < g.cx0) x = g.cx0; if (y < g.cy0) y = g.cy0; if (x1 > g.cx1) x1 = g.cx1; if (y1 > g.cy1) y1 = g.cy1;
  if (nHits < 72 && x1 > x && y1 > y) hits[nHits++] = {(int16_t)x, (int16_t)y, (int16_t)(x1 - x), (int16_t)(y1 - y), (uint8_t)a, arg};
}
void Ui::touch(int kind, int x, int y) {
  unseen = false;
  if (kind == 0) { down = true; drag = false; downX = lastX = x; downY = lastY = y; pressed = -1; for (int i = nHits - 1; i >= 0; i--) { Hit& h = hits[i]; if (x >= h.x && x < h.x + h.w && y >= h.y && y < h.y + h.h) { pressed = i; break; } }
    // just beside a button, as happens with gloves: the nearest one
    if (pressed < 0) { int best = 14; for (int i = nHits - 1; i >= 0; i--) { Hit& h = hits[i]; int dx = x < h.x ? h.x - x : x >= h.x + h.w ? x - h.x - h.w + 1 : 0, dy = y < h.y ? h.y - y : y >= h.y + h.h ? y - h.y - h.h + 1 : 0, d = dx > dy ? dx : dy; if (d < best) { best = d; pressed = i; } } }
    heldAt = hal.ms(); held = false; dirty = true; return; }
  if (!down) return;
  if (kind == 1) {
    int slack = pressed < 0 ? 10 : page == MAP || scrollMax <= 0 ? 36 : 18;                 // a firm press moves a little: that is still a press
    if (!drag && abs(x - downX) + abs(y - downY) > slack) { drag = true; pressed = -1; dirty = true; }
    if (drag) {
      if (page == MAP) { double s = 256.0 * (1 << mz); mx -= (x - lastX) / s; my -= (y - lastY) / s; follow = false; }
      else if (scrollMax > 0) { scroll -= y - lastY; if (scroll < 0) scroll = 0; if (scroll > scrollMax) scroll = scrollMax; stick = scroll >= scrollMax; }
      dirty = true;
    }
    lastX = x; lastY = y; return;
  }
  down = false; int p = pressed; pressed = -1; dirty = true;
  if (!drag && !held && p >= 0 && p < nHits) { Hit h = hits[p]; if (h.act != NOTHING) doit((Act)h.act, h.arg); }
}
char* Ui::draftOf(uint32_t w, bool make) { for (Draft& d : draft) if (d.who == w) return d.s; if (!make) return nullptr; for (Draft& d : draft) if (!d.s[0]) { d.who = w; return d.s; } Draft& d = draft[draftN++ % 6]; d.who = w; return d.s; }
void Ui::open(Page p) {
  if (page == CHAT && p != CHAT) { if (char* s = draftOf(who, *edit)) strcpy(s, edit); }      // kept until you come back
  if (p != page) { scroll = 0; stick = p == CHAT; } page = p; sure = false; if (p >= CHATS && p <= ME) tab = p; dirty = true; }
void Ui::typed(const char* s) {
  size_t max = page == CHAT ? TEXT_LEN : NAME_LEN, n = strlen(edit); if (n + strlen(s) <= max) strcat(edit, s);
  if (!syms) shift = page != CHAT ? *s == ' ' : false;
}
void Ui::doit(Act a, int32_t v) {
  Contact* c = me.find(who); bool wasSure = sure; sure = false;
  switch (a) {
    case KEY: { char b[3]; if (v < 128) { b[0] = v; b[1] = 0; } else { b[0] = 0xC0 | v >> 6; b[1] = 0x80 | (v & 63); b[2] = 0; } typed(b); break; }
    case SHIFT: shift = !shift; break;
    case SYMS: syms = !syms; break;
    case BACKSP: { size_t n = strlen(edit); while (n && ((uint8_t)edit[n - 1] & 0xC0) == 0x80) n--; if (n) edit[n - 1] = 0; if (!edit[0]) shift = true; break; }
    case DONE:
      while (*edit && edit[strlen(edit) - 1] == ' ') edit[strlen(edit) - 1] = 0;
      if (page == SETUP) { if (*edit) { bool first = !me.ready(); me.setName(edit); open(first ? FRIENDSP : ME); } }
      else if (backTo == ADD) { uint32_t n = atol(dial); if (Contact* k = me.add(n, edit)) n = k->number; who = n; dial[0] = 0; tab = FRIENDSP; open(CONTACT); }
      else { me.rename(who, edit); open(CONTACT); }
      break;
    case TAB: open((Page)v); break;
    case OPENCHAT: { who = v; char* s = draftOf(who, false); strcpy(edit, s ? s : ""); } shift = !*edit; syms = false; me.markRead(who); open(CHAT); break;
    case OPENCONTACT: who = v; open(CONTACT); break;
    case OPENADD: dial[0] = 0; open(ADD); break;
    case OPENNEARBY: me.lookNearby(); open(NEARBYP); break;
    case SEARCH: me.lookNearby(); break;
    case DIGIT: { size_t n = strlen(dial); if (v < 0) { if (n) dial[n - 1] = 0; } else if (n < 7) { dial[n] = '0' + v; dial[n + 1] = 0; } break; }
    case ADDNEXT: edit[0] = 0; for (int i = 0; i < me.nNearby; i++) if (me.nearby[i].number == (uint32_t)atol(dial)) strcpy(edit, me.nearby[i].name); shift = !edit[0]; syms = false; backTo = ADD; open(NAME); break;
    case ASKNEAR: who = v; if (c = me.find(v)) v = c->real; if ((c = me.add(v))) who = c->number; tab = FRIENDSP; open(CONTACT); break;
    case ACCEPTA: me.accept(v); break;
    case DECLINE: me.remove(v); if (page == CONTACT) open(FRIENDSP); break;
    case SENDT: if (me.sendText(who, edit)) { edit[0] = 0; shift = true; stick = true; } break;
    case BACK: if (page == CHAT || page == ADD || page == NEARBYP || page == CONTACT) open(page == ADD || page == NEARBYP ? FRIENDSP : tab); else if (page == NAME || page == OWNNUM) { if (page == OWNNUM) dial[0] = 0; open(backTo); } else if (page == SHARE) open(CONTACT); else if (page == QUICKP) open(CHAT); else if (page == SETUP || page == SETTINGS) open(ME); break;
    case RENAME: if (c) { strcpy(edit, c->name); shift = false; syms = false; backTo = CONTACT; open(NAME); } break;
    case SAMECODE: me.checked(who); break;
    case REMOVEA: if (wasSure) { me.remove(who); open(FRIENDSP); } else { sure = true; sureAt = hal.ms(); } break;
    case OPENQUICK: open(QUICKP); break;
    case QUICK: if (v >= 0 && v < NQUICK) me.sendText(who, QUICKS[v]); if (v == NQUICK - 1 && c && !c->sharing) me.share(who, 3600); open(CHAT); break;      // help is no use when they do not know where
    case SHAREA: open(SHARE); break;
    case SHAREFOR: me.share(who, v); open(CONTACT); break;
    case STOPA: me.stopSharing(v); break;
    case RELAY: me.setRelay((me.relay + 1) % 3); break;
    case HAND: me.setRightHand(!me.rightHand); break;
    case TALKMODE: me.setClipMode(!me.clipMode); break;
    case OPENSET: open(SETTINGS); break;
    case VOLUME: me.setVolume(me.volume + 1); break;
    case PLAY: if (v >= 0 && v < me.nMessages) io.play(me.messages[v].number, me.messages[v].seq); break;
    case STOPALL: for (int i = 0; i < me.nContacts; i++) me.stopSharing(me.contacts[i].number); break;
    case ONMAP: if (c && c->pos.ok) { pick = who; follow = false; placed = true; centre(c->pos); if (mz < 14) mz = 14; open(MAP); } break;
    case PICK: pick = v; if (Contact* k = me.find(v)) if (k->pos.ok) { centre(k->pos); follow = false; } break;
    case ZIN: if (mz < 17) mz++; break;
    case ZOUT: if (mz > 3) mz--; break;
    case LOCATE: follow = true; pick = 0; if (mz < 13) mz = 14; break;
    case FIT: {
      double x0 = 2, x1 = -1, y0 = 2, y1 = -1; double kx = mx, ky = my; auto inc = [&](const Fix& f) { centre(f); if (mx < x0) x0 = mx; if (mx > x1) x1 = mx; if (my < y0) y0 = my; if (my > y1) y1 = my; };
      if (me.fix.ok) inc(me.fix); for (int i = 0; i < me.nContacts; i++) if (me.contacts[i].pos.ok) inc(me.contacts[i].pos);
      if (x1 < 0) { mx = kx; my = ky; break; } mx = (x0 + x1) / 2; my = (y0 + y1) / 2; follow = false; for (mz = 16; mz > 3; mz--) { double s = 256.0 * (1 << mz); if ((x1 - x0) * s < W - 110 && (y1 - y0) * s < 230) break; } break; }
    case EDITME: strcpy(edit, me.name); shift = false; syms = false; open(SETUP); break;
    case NEWNUM: snprintf(dial, sizeof dial, "%u", (unsigned)(1000000 + hal.rnd() % 9000000) % 10000000u); break;
    case OPENNUM: dial[0] = 0; backTo = page; open(OWNNUM); break;
    case TAKENUM: { uint32_t n = atol(dial); if (n == me.number || me.pickNumber(n)) { dial[0] = 0; open(backTo); } break; }
    case VISIBLE: me.setVisible(!me.visible); break;
    default: break;
  }
  dirty = true;
}
// ------------------------------------------------------------------ pieces
bool Ui::button(int x, int y, int w, const char* s, Act a, int32_t arg, int st) {   // 0 main, 1 quiet, 2 red text
  bool p = pressed >= 0 && pressed < 72 && hits[pressed].act == a && hits[pressed].arg == arg && down;
  g.round(x, y, w, 44, 12, p ? (st ? rgb(0x46504D) : rgb(0xFFA97E)) : st ? CARD2 : HOT); g.text(x + (w - widthOf(s, B16)) / 2, y + 13, s, B16, st == 0 ? ONHOT : st == 2 ? BAD : INK); hit(x, y, w, 44, a, arg); return p;
}
void Ui::chevron(int x, int y, bool l, uint16_t c) { float a = l ? x + 8 : x, b = l ? x : x + 8; g.line(a, y - 8, b, y, 2.4f, c); g.line(b, y, a, y + 8, 2.4f, c); }
void Ui::tick(int x, int y, uint16_t c) { g.line(x, y, x + 3, y + 4, 1.8f, c); g.line(x + 3, y + 4, x + 10, y - 4, 1.8f, c); }
void Ui::header(const char* title, bool back) {
  int x = 16; if (back) { chevron(16, 27, true, INK); hit(0, 0, 56, TOP, BACK); x = 42; }
  char b[16]; snprintf(b, 16, "%d%%", battery); int bw = battery ? widthOf(b, F13) : 0; g.text(x, 13, title, B22, INK, W - x - 24 - bw - (back ? 0 : 30));
  if (battery) g.text(W - 16 - bw, 20, b, F13, charging ? GOOD : battery < 15 ? BAD : DIM);
  if (!back) { int gx = W - 28 - bw; uint16_t c = me.fix.ok ? GOOD : CARD2; g.disc(gx, 27, 5, c); g.disc(gx, 27, 2, BG); }     // GPS light
}
void Ui::tabs() {
  static const char* n[] = {"Chats", "Friends", "Map", "Me"}; g.rect(0, H - BAR, W, BAR, CARD); int un = 0, rq = 0;
  for (int i = 0; i < me.nContacts; i++) { un += me.contacts[i].unread; rq += me.contacts[i].state == ASKS_ME; }
  for (int i = 0; i < 4; i++) {
    int cx = 40 + i * 80; bool on = tab == CHATS + i; uint16_t c = on ? HOT : DIM; int y = H - BAR + 19;
    if (i == 0) { g.round(cx - 11, y - 9, 22, 16, 5, c); g.line(cx - 4, y + 6, cx - 7, y + 10, 4, c); }
    if (i == 1) { g.disc(cx, y - 5, 5, c); g.clip(0, 0, W, y + 10); g.disc(cx, y + 12, 10, c); g.unclip(); }
    if (i == 2) { g.disc(cx, y - 3, 7, c); for (int k = 0; k < 8; k++) g.line(cx - 5 + k * .6f, y + k, cx + 5 - k * .6f, y + k, 1.4f, c); g.disc(cx, y - 3, 2.6f, CARD); }
    if (i == 3) { g.round(cx - 7, y - 10, 14, 21, 3, c); g.rect(cx - 5, y - 7, 10, 12, CARD); }
    g.text(cx - widthOf(n[i], F13) / 2, H - 21, n[i], F13, c);
    if (int k = i == 0 ? un : i == 1 ? rq : 0) { char b[8]; snprintf(b, 8, "%d", k); g.disc(cx + 14, y - 8, 9, BAD); g.text(cx + 14 - widthOf(b, F13) / 2, y - 16, b, F13, BG); }
    hit(i * 80, H - BAR, 80, BAR, TAB, CHATS + i);
  }
}
void Ui::keyboard(int y, const char* done, bool can) {
  static const char *A[] = {"qwertyuiop", "asdfghjkl", "zxcvbnm"}, *S[] = {"1234567890", "@#&-+()/:", ",?!'\";_"};
  g.rect(0, y, W, H - y, CARD); const char** R = syms ? S : A;
  auto key = [&](int x, int yy, int w, const char* s, Act a, int32_t v, uint16_t bg, uint16_t fg) { bool p = down && pressed >= 0 && hits[pressed].act == a && hits[pressed].arg == v; g.round(x + 2, yy + 3, w - 4, 38, 7, p ? HOT : bg); const Font& f = strlen(s) > 1 ? F13 : B16; g.text(x + (w - widthOf(s, f)) / 2, yy + (strlen(s) > 1 ? 14 : 12), s, f, p ? ONHOT : fg); hit(x, yy, w, 44, a, v); };
  for (int r = 0; r < 3; r++) { int n = strlen(R[r]), x = (W - n * 32) / 2; for (int i = 0; i < n; i++) { char s[2] = {R[r][i], 0}; if (!syms && shift) s[0] -= 32; key(x + i * 32, y + 2 + r * 44, 32, s, KEY, s[0], CARD2, INK); } }
  if (!syms) key(0, y + 90, 46, shift ? "ABC" : "abc", SHIFT, 0, shift ? DIM : CARD, shift ? BG : INK); else key(0, y + 90, 46, "\xC3\xA9", KEY, 0xE9, CARD2, INK);
  key(W - 46, y + 90, 46, "del", BACKSP, 0, CARD, INK);
  key(0, y + 134, 54, syms ? "abc" : "123", SYMS, 0, CARD, INK); key(54, y + 134, 150, "space", KEY, ' ', CARD2, DIM); key(204, y + 134, 32, ".", KEY, '.', CARD2, INK);
  g.round(238, y + 137, W - 240, 38, 7, can ? HOT : CARD2); g.text(238 + (W - 240 - widthOf(done, B16)) / 2, y + 146, done, B16, can ? ONHOT : DIM); hit(236, y + 134, W - 236, 44, can ? (page == CHAT ? SENDT : DONE) : NOTHING);
}
void Ui::field(int x, int y, int w, const char* hint) {
  g.round(x, y, w, 44, 12, CARD); g.clip(x + 12, y, w - 24, 44); int tw = widthOf(edit, F16), tx = x + 13 - (tw > w - 32 ? tw - w + 32 : 0);
  if (*edit) g.text(tx, y + 13, edit, F16, INK); else g.text(x + 18, y + 13, hint, F16, DIM); g.rect(tx + tw + 1, y + 12, 2, 20, HOT); g.unclip();
}
void Ui::face(float x, float y, float r, const Contact& c) {
  g.disc(x, y, r, FACES[c.number % 8]); const char* s = c.name; char b[3] = {0}; if (*s) { b[0] = *s; if ((uint8_t)*s >= 0xC0) b[1] = s[1]; if (b[0] >= 'a' && b[0] <= 'z') b[0] -= 32; } else b[0] = '#';
  const Font& f = r > 25 ? B34 : r > 16 ? B22 : B16; g.text((int)(x - widthOf(b, f) / 2.f + .5f), (int)(y - f.base * .62f + .5f), b, f, BG);
}
void Ui::ago(uint32_t ms, char* o, size_t n) { uint32_t s = ms / 1000; if (s < 10) snprintf(o, n, "just now"); else if (s < 60) snprintf(o, n, "%u s ago", (unsigned)s); else if (s < 3600) snprintf(o, n, "%u min ago", (unsigned)(s / 60)); else if (s < 172800) snprintf(o, n, "%u h ago", (unsigned)(s / 3600)); else snprintf(o, n, "%u days ago", (unsigned)(s / 86400)); }
void Ui::away(const Contact& c, char* o, size_t n) {
  if (!me.fix.ok || !c.pos.ok) { snprintf(o, n, "%s", c.pos.ok ? "Waiting for your own GPS" : "No position"); return; }
  double d = metres(me.fix, c.pos); const char* w = compass8(bearing(me.fix, c.pos)); if (d < 15) snprintf(o, n, "Right here"); else if (d < 1000) snprintf(o, n, "%d m %s", (int)(d / 10 + .5) * 10, w); else snprintf(o, n, "%.1f km %s", d / 1000, w);
}
int Ui::wrap(int x, int y, int w, const char* s, const Font& f, uint16_t c, bool paint, int* widest) {
  int lines = 0; if (widest) *widest = 0;
  while (*s) { const char *e = s, *sp = nullptr; int cw = 0; while (*e) { const char* q = e; int a = f.g[nextChar(q)].adv; if (cw + a > w) break; cw += a; if (*e == ' ') sp = e; e = q; } if (*e && sp) e = sp; if (e == s) nextChar(e);
    char b[TEXT_LEN + 1]; size_t n = e - s; if (n > TEXT_LEN) n = TEXT_LEN; memcpy(b, s, n); b[n] = 0; if (paint) g.text(x, y + lines * f.line, b, f, c); if (widest) { int k = widthOf(b, f); if (k > *widest) *widest = k; } lines++; s = e; while (*s == ' ') s++; }
  return lines * f.line;
}
void Ui::empty(const char* a, const char* b, int y) { g.text((W - widthOf(a, B16)) / 2, y, a, B16, INK); int x = 40; int h = 0, w; h = wrap(x, 0, 240, b, F16, DIM, false, &w); (void)h; wrap((W - w) / 2, y + 28, 240, b, F16, DIM, true); }
// ------------------------------------------------------------------ pages
void Ui::setup() {
  bool first = !me.ready(); header(first ? "Hail 915" : "Your name", !first); char n[12]; numberText(me.number, n);
  if (first) { g.text(16, 66, "Your number", F16, DIM); g.text(16, 88, n, B34, INK); button(218, 84, 86, "Change", OPENNUM, 0, 1); wrap(16, 136, 288, me.numberClash ? "Taken nearby. Pick another." : me.checking() ? "Asking nearby if it is free..." : "Friends add you with this number.", F16, me.numberClash ? BAD : DIM, true); g.text(16, 180, "Your name", F16, DIM); field(16, 204, 288, "Type a name"); }
  else { field(16, 72, 288, "Type a name"); wrap(16, 130, 288, "Friends who have not renamed you see this name.", F16, DIM, true); }
  keyboard(300, first ? "Start" : "Save", *edit);
}
Ui::Title Ui::titled(const Contact& c) { Title t; if (c.name[0]) snprintf(t.s, sizeof t.s, "%s", c.name); else numberText(c.real, t.s); return t; }
void Ui::chats() {
  header("Chats", false); g.clip(0, TOP, W, LISTH); int y = TOP - scroll, n = 0; uint32_t done[MAX_CONTACTS];
  for (int i = me.nMessages - 1; i >= -me.nContacts; i--) {          // newest talk first, then friends without messages
    uint32_t num = i >= 0 ? me.messages[i].number : me.contacts[-i - 1].number; bool d = false; for (int k = 0; k < n; k++) d |= done[k] == num; Contact* c = me.find(num); if (d || !c || (i < 0 && c->state != FRIENDS)) continue; done[n++] = num;
    face(38, y + 34, 21, *c); g.text(72, y + 13, titled(*c).s, B16, INK, c->live ? 150 : 170);
    char* half = c->unread ? nullptr : draftOf(num, false); if (half && *half) { int x = g.text(72, y + 36, "Draft: ", F16, HOT); g.text(x, y + 36, half, F16, DIM, W - x - 50); }
    if (i >= 0) { Message& m = me.messages[i]; int x = 72; if (!half || !*half) { if (m.state != INCOMING) { if (m.state == DELIVERED) tick(72, y + 47, GOOD); else { g.disc(77, y + 45, 4, DIM); g.disc(77, y + 45, 2.4f, BG); } x = 90; } g.text(x, y + 36, m.shown(), F16, c->unread ? INK : DIM, W - x - 50); }
      if (uint32_t e = hal.epoch()) if (m.epoch && e >= m.epoch && e - m.epoch < 4000000) { char b[20]; ago((e - m.epoch) * 1000, b, 20); g.text(W - 16 - widthOf(b, F13), y + 15, b, F13, DIM); } }
    else if (!half || !*half) g.text(72, y + 36, "Say hello", F16, DIM);
    if (c->unread) { char b[6]; snprintf(b, 6, "%d", c->unread); g.disc(W - 28, y + 45, 11, HOT); g.text(W - 28 - widthOf(b, F13) / 2, y + 37, b, F13, ONHOT); }
    g.rect(72, y + 67, W - 72, 1, CARD); hit(0, y, W, 68, OPENCHAT, num); y += 68;
  }
  scrollMax = y + scroll - TOP - LISTH; g.unclip(); if (!n) { empty("No chats yet", "Add a friend by number, or find people nearby.", 170); button(70, 270, 180, "Add a friend", TAB, FRIENDSP); } tabs();
}
void Ui::friends() {
  header("Friends", false); g.clip(0, TOP, W, LISTH); int y = TOP - scroll; char b[40];
  button(16, y + 4, 140, "Add number", OPENADD); button(164, y + 4, 140, "Nearby", OPENNEARBY, 0, 1); y += 60;
  for (int pass = 0; pass < 2; pass++) for (int i = 0; i < me.nContacts; i++) {
    Contact& c = me.contacts[i]; if ((c.state == ASKS_ME) != (pass == 0)) continue; numberText(c.real, b);
    if (pass == 0) { g.round(12, y, W - 24, 112, 14, CARD); face(44, y + 32, 20, c); g.text(76, y + 12, c.name[0] ? c.name : "No name", B16, INK, 210); snprintf(b + 8, 30, me.twin(c) ? ", also on your list" : " wants to add you"); g.text(76, y + 34, b, F13, DIM); button(24, y + 60, 132, "Accept", ACCEPTA, c.number); button(164, y + 60, 132, "Decline", DECLINE, c.number, 1); y += 122; continue; }
    face(38, y + 32, 20, c); g.text(72, y + 11, c.name[0] ? c.name : b, B16, INK, 200); uint16_t col = DIM; char s[44];
    if (c.state == ASKED) snprintf(s, 44, "Request sent"); else if (c.state == NONE) snprintf(s, 44, "Not connected"); else if (c.calling) snprintf(s, 44, "Connecting..."); else if (c.asleep) snprintf(s, 44, "In standby"); else if (c.live) { char q[24]; away(c, q, 24); if (c.hops) snprintf(s, 44, "Live: %s, over %d", q, c.hops); else snprintf(s, 44, "Live: %s", q); col = GOOD; } else if (c.lastSeen()) { char q[24]; ago(hal.ms() - c.lastSeen(), q, 24); if (c.hops) snprintf(s, 44, "Over %d others, %s", c.hops, q); else snprintf(s, 44, "Heard %s", q); } else snprintf(s, 44, "Not heard yet");
    g.text(72, y + 34, s, F13, col, 220); chevron(W - 26, y + 32, false, DIM); g.rect(72, y + 63, W - 72, 1, CARD); hit(0, y, W, 64, OPENCONTACT, c.number); y += 64;
  }
  scrollMax = y + scroll - TOP - LISTH; g.unclip(); if (!me.nContacts) { numberText(me.number, b); empty("Nobody here yet", "Type a friend's number, or give them yours:", 170); g.text((W - widthOf(b, B34)) / 2, 262, b, B34, INK); } tabs();
}
void Ui::keypad() {                              // what is typed so far, and the keys
  size_t l = strlen(dial); char b[12] = "___-____"; for (size_t i = 0; i < l; i++) b[i < 3 ? i : i + 1] = dial[i]; int x = (W - 7 * 21 - 16) / 2;
  for (int i = 0; i < 8; i++) { char s[2] = {b[i], 0}; g.text(x + (i == 3 ? 3 : 0), 72, i == 3 ? "-" : s, B34, i == 3 || b[i] == '_' ? DIM : INK); x += i == 3 ? 20 : 21; }
  static const char* K[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "", "0", "del"};
  for (int i = 0; i < 12; i++) if (*K[i]) { int kx = 34 + (i % 3) * 88, ky = 130 + (i / 3) * 62, v = i == 11 ? -1 : i == 10 ? 0 : i + 1; bool p = down && pressed >= 0 && hits[pressed].act == DIGIT && hits[pressed].arg == v; g.round(kx, ky, 76, 52, 14, p ? HOT : CARD); const Font& f = i == 11 ? B16 : B22; g.text(kx + (76 - widthOf(K[i], f)) / 2, ky + (i == 11 ? 17 : 13), K[i], f, p ? ONHOT : INK); hit(kx, ky, 76, 52, DIGIT, v); }
}
void Ui::add() {
  header("Add a friend", true); keypad(); uint32_t n = atol(dial); size_t l = strlen(dial);
  Contact* c = me.findReal(n); const char* why = n == me.number ? "That is your own number" : c && (c->state == FRIENDS) ? "Already your friend" : nullptr;
  if (l == 7 && !why) button(34, 394, 252, "Next", ADDNEXT); else { g.round(34, 394, 252, 44, 12, CARD); const char* s = why && l == 7 ? why : "Next"; g.text((W - widthOf(s, B16)) / 2, 407, s, B16, DIM); }
}
void Ui::ownNumber() {
  header("Pick your number", true); keypad(); bool full = strlen(dial) == 7, good = full && Node::goodNumber(atol(dial)); button(34, 394, 122, "Random", NEWNUM, 0, 1);
  if (good) button(164, 394, 122, "Use it", TAKENUM); else { g.round(164, 394, 122, 44, 12, CARD); const char* s = full ? "Not with 0" : "Use it"; g.text(164 + (122 - widthOf(s, B16)) / 2, 407, s, B16, DIM); }
}
void Ui::nameIt() {
  Contact* c = me.find(who); bool a = backTo == ADD; header(a ? "Name them" : "Rename", true); char b[12]; numberText(a ? atol(dial) : c ? c->real : who, b); g.text(16, 64, b, F16, DIM); field(16, 92, 288, "Name"); wrap(16, 148, 288, a ? "Leave it empty to use the name they chose." : "Only you see this name.", F16, DIM, true); keyboard(300, a ? "Ask" : "Save", a || *edit);
}
void Ui::nearbyPage() {
  header("Nearby", true); g.clip(0, TOP, W, H - TOP); int y = TOP - scroll; if (!me.nNearby) empty("Listening...", "People in range who are visible show up here.", 170);
  for (int i = 0; i < me.nNearby; i++) { Nearby& n = me.nearby[i]; Contact t; t.number = n.number; strcpy(t.name, n.name); Contact* c = me.findReal(n.number); char b[40]; numberText(n.number, b); face(38, y + 32, 20, t); g.text(72, y + 11, n.name, B16, INK, 130); snprintf(b + 8, 30, "  %d dBm", n.rssi); g.text(72, y + 34, b, F13, DIM);
    if (c && c->state == FRIENDS) g.text(W - 16 - widthOf("Friend", F13), y + 25, "Friend", F13, GOOD); else if (c && c->state == ASKED) g.text(W - 16 - widthOf("Request sent", F13), y + 25, "Request sent", F13, DIM); else button(W - 96, y + 10, 80, c && c->state == ASKS_ME ? "Accept" : "Add", ASKNEAR, n.number); y += 64; }
  scrollMax = y + scroll - H + 60; g.unclip(); g.rect(0, H - 60, W, 60, BG); button(16, H - 54, 288, "Look again", SEARCH, 0, 1);
}
void Ui::contact() {
  Contact* c = me.find(who); if (!c) { open(FRIENDSP); friends(); return; } char b[64]; numberText(c->real, b); header("Contact", true);
  face(52, 92, 30, *c); g.text(98, 68, c->name[0] ? c->name : "No name", B22, INK, 206); g.text(98, 98, b, F16, DIM); int y = 140;
  if (c->state == ASKS_ME) { y += wrap(16, y, 288, "Wants to be friends. Friends can write to you and share where they are.", F16, INK, true) + 10; if (me.twin(*c)) y += wrap(16, y, 288, "Someone else on your list has this number too, with another key. This is a different Hail, or theirs was reset. Compare the code after you accept.", F13, HOT, true) + 10; button(16, y, 140, "Accept", ACCEPTA, who); button(164, y, 140, "Decline", DECLINE, who, 1); return; }
  if (c->state == FRIENDS) {
    button(16, y, 288, "Message", OPENCHAT, who); y += 54;
    if (c->sharing) { button(16, y, 288, "Stop sharing my location", STOPA, who, 1); char q[60]; if (c->shareUntil) snprintf(q, 60, "They see where you are for %u more min", (unsigned)((c->shareUntil - hal.ms() + 59999) / 60000)); else snprintf(q, 60, "They see where you are until you stop"); y += 52; g.text(16, y, q, F13, HOT); y += 28; }
    else { button(16, y, 288, "Share my location", SHAREA, 0, 1); y += 54; }
    if (c->pos.ok) { button(16, y, 288, "Show on the map", ONMAP, 0, 1); y += 54; char q[24], a[24]; away(*c, q, 24); ago(hal.ms() - c->posAt, a, 24); snprintf(b, 64, "%s, %s", q, a); g.text(16, y, b, F16, INK); y += 26; }
    if (c->hops && c->lastSeen()) { char a[24]; ago(hal.ms() - c->meshAt, a, 24); if (c->hops == 1) snprintf(b, 64, "Through 1 other Hail, %s", a); else snprintf(b, 64, "Through %d other Hails, %s", c->hops, a); g.text(16, y, b, F16, DIM); } else if (c->heard) { char a[24]; ago(hal.ms() - c->heardAt, a, 24); snprintf(b, 64, "Signal %d dBm, %s", c->rssi, a); g.text(16, y, b, F16, DIM); } else g.text(16, y, "Not heard since start", F16, DIM);
    y += 26; if (!c->k.ready) g.text(16, y, "Agreeing on the encryption...", F13, DIM);
    else { g.round(16, y, 288, 36, 12, CARD); snprintf(b, 64, "Code %03u %03u", (unsigned)(c->k.code / 1000), (unsigned)(c->k.code % 1000)); g.text(28, y + 9, b, F16, INK); const char* q = c->k.checked ? "Compared" : "Same on theirs? Tap"; g.text(292 - widthOf(q, F13), y + 11, q, F13, c->k.checked ? GOOD : HOT); hit(16, y, 288, 36, SAMECODE); }
  } else { wrap(16, y, 288, c->state == ASKED ? "Request sent. It keeps trying until they are in range and accept." : "You are not connected.", F16, DIM, true); if (c->state == NONE) button(16, y + 40, 288, "Ask again", ASKNEAR, who); }
  button(16, H - 60, 140, "Rename", RENAME, 0, 1); button(164, H - 60, 140, sure ? "Tap to confirm" : "Remove", REMOVEA, 0, 2);
}
void Ui::sharePage() {
  Contact* c = me.find(who); header("Share location", true); char b[80]; snprintf(b, 80, "%s sees you move on their map for:", c ? titled(*c).s : "This friend"); wrap(16, 64, 288, b, F16, INK, true);
  button(16, 116, 288, "15 minutes", SHAREFOR, 900); button(16, 170, 288, "1 hour", SHAREFOR, 3600, 1); button(16, 224, 288, "8 hours", SHAREFOR, 28800, 1); button(16, 278, 288, "Until I stop", SHAREFOR, 0, 1);
  wrap(16, 342, 288, "Encrypted: only the friends you share with can read it.", F16, DIM, true); if (!me.fix.ok) wrap(16, 416, 288, "No GPS yet. Sharing starts when it has a position.", F16, HOT, true);
}
void Ui::quickPage() {                          // for gloves and in a hurry: one press sends it
  Contact* c = me.find(who); if (!c || c->state != FRIENDS) { open(c ? CHAT : CHATS); dirty = true; return; } char b[64]; snprintf(b, sizeof b, "Send to %s", titled(*c).s); header(b, true);
  auto big = [&](int x, int y, int w, int i) { bool p = down && pressed >= 0 && hits[pressed].act == QUICK && hits[pressed].arg == i; g.round(x, y, w, 52, 12, p ? HOT : CARD2); bool help = i == NQUICK - 1; g.text(x + (w - widthOf(QUICKS[i], B16)) / 2, y + (help ? 7 : 17), QUICKS[i], B16, p ? ONHOT : help ? BAD : INK); if (help) { const char* s = "and shares your location for 1 hour"; g.text(x + (w - widthOf(s, F13)) / 2, y + 29, s, F13, p ? ONHOT : DIM); } hit(x, y, w, 52, QUICK, i); };
  for (int i = 0; i < 3; i++) big(12 + i * 101, 62, 94, i); for (int i = 3; i < NQUICK; i++) big(12, 62 + (i - 2) * 59, 296, i);
}
bool Ui::gap(int i, char* o, size_t n) {
  uint32_t e = hal.epoch(), at = me.messages[i].epoch; if (!e || !at || at > e || e - at > 4000000) return false;
  for (int k = i - 1; k >= 0; k--) if (me.messages[k].number == me.messages[i].number) { if (at - me.messages[k].epoch < 1200) return false; break; }
  if (e - at < 600) return false; ago((e - at) * 1000, o, n); return true;
}
void Ui::chat() {
  Contact* c = me.find(who); if (!c) { open(CHATS); chats(); return; } if (c->unread && !unseen) me.markRead(who); header(c->calling ? "Connecting..." : titled(*c).s, true); hit(56, 0, 200, TOP, OPENCONTACT, who);
  int kb = 300, bot = kb - 50; g.clip(0, TOP, W, bot - TOP); int total = 8; for (int i = 0; i < me.nMessages; i++) if (me.messages[i].number == who) { char q[24]; total += wrap(0, 0, 214, me.messages[i].shown(), F16, INK, false) + 24 + (gap(i, q, 24) ? 24 : 0); }
  scrollMax = total - (bot - TOP); if (scrollMax < 0) scrollMax = 0; if (stick || scroll > scrollMax) scroll = scrollMax; int y = TOP + 6 - scroll; if (total < bot - TOP) y = bot - total;
  for (int i = 0; i < me.nMessages; i++) { Message& m = me.messages[i]; if (m.number != who) continue; char q[24]; if (gap(i, q, 24)) { g.text((W - widthOf(q, F13)) / 2, y + 2, q, F13, DIM); y += 24; } int w, h = wrap(0, 0, 214, m.shown(), F16, INK, false, &w); bool mine = m.state != INCOMING; int bw = w + 24 + (mine ? 16 : 0), x = mine ? W - 12 - bw : 12;
    if (y + h + 18 > TOP && y < bot) { g.round(x, y, bw, h + 16, 14, mine ? rgb(0x1D5A46) : CARD2); wrap(x + 12, y + 7, 214, m.shown(), F16, m.voice() ? HOT : INK, true); if (m.voice()) hit(x, y, bw, h + 16, PLAY, i); if (mine) { if (m.state == DELIVERED) tick(x + bw - 20, y + h + 3, INK); else { g.disc(x + bw - 14, y + h + 2, 4.4f, INK); g.disc(x + bw - 14, y + h + 2, 2.6f, rgb(0x1D5A46)); } } } y += h + 24; }
  if (total == 8) g.text((W - widthOf("No messages yet", F16)) / 2, 150, "No messages yet", F16, DIM); g.unclip();
  if (c->state != FRIENDS) { g.rect(0, bot, W, H - bot, BG); wrap(24, bot + 40, 272, "You can write once you are friends.", F16, DIM, true); return; }
  if (*edit) field(10, bot + 2, 300, "Message"); else { field(10, bot + 2, 210, "Message"); button(228, bot + 2, 82, "Quick", OPENQUICK, 0, 1); } keyboard(kb, "Send", *edit);
}
void Ui::mePage() {
  header("Me", false); char b[48]; g.clip(0, TOP, W, LISTH); int y = TOP - scroll; g.text(16, y + 4, "Your number", F16, DIM); numberText(me.number, b); g.text(16, y + 26, b, B34, INK); g.text(16, y + 74, me.name, B22, INK, 190); button(218, y + 66, 86, "Edit", EDITME, 0, 1); y += 118; button(16, y, 288, "Settings", OPENSET, 0, 1); y += 56;
  if (me.numberClash) y += wrap(16, y, 288, me.nContacts ? "Another Hail in range uses this number too. Agree on who changes." : "Another Hail in range has this number. Pick another one in Settings.", F16, BAD, true) + 10;
  auto row = [&](const char* k, const char* v, uint16_t c) { g.text(16, y + 9, k, F16, DIM); g.text(W - 16 - widthOf(v, F16), y + 9, v, F16, c); g.rect(16, y + 37, W - 32, 1, CARD); y += 38; };
  if (me.fix.ok) snprintf(b, 48, "%d satellites", satellites); else snprintf(b, 48, satellites ? "Searching, %d seen" : "Searching", satellites); row("GPS", b, me.fix.ok ? GOOD : INK);
  if (me.fix.ok) { snprintf(b, 48, "%.5f, %.5f", me.fix.lat / 1e7, me.fix.lon / 1e7); row("Position", b, INK); } row("Radio", radioOk ? "Working" : "Not answering", radioOk ? GOOD : BAD); row("Map card", cardOk ? "Found" : "Missing", cardOk ? GOOD : BAD); row("Phone", phone ? "Connected" : "Not connected", phone ? GOOD : INK);
  snprintf(b, 48, "%u sent, %u heard", (unsigned)me.sentPackets, (unsigned)me.gotPackets); row("Packets", b, INK); snprintf(b, 48, "%u", (unsigned)me.passedOn); row("Passed on for others", b, INK); y += 8;
  if (int k = me.sharingWith()) { snprintf(b, 48, "Stop sharing location (%d)", k); button(16, y, 288, b, STOPALL, 0, 2); y += 52; }
  scrollMax = y + scroll - TOP - LISTH; g.unclip(); tabs();
}
void Ui::settingsPage() {                       // one row for each setting, a tap goes to the next choice
  header("Settings", true); g.clip(0, TOP, W, H - TOP); int y = TOP - scroll;
  auto row = [&](const char* name, const char* about, const char* value, Act a) {
    bool on = pressed >= 0 && hits[pressed].act == a; if (on) g.rect(0, y, W, 63, CARD); g.text(16, y + 11, name, B16, INK); g.text(16, y + 35, about, F13, DIM); g.text(W - 16 - widthOf(value, B16), y + 11, value, B16, HOT); g.rect(16, y + 63, W - 32, 1, CARD); hit(0, y, W, 64, a); y += 64; };
  row("Talk button", me.clipMode ? "Records, then sends it when you let go" : "They hear you while you speak", me.clipMode ? "Voice message" : "Walkie-talkie", TALKMODE);
  row("Holding hand", me.rightHand ? "Talk is on the right, Power on the left" : "Talk is on the left, Power on the right", me.rightHand ? "Right" : "Left", HAND);
  row("Speaker", "For talking and voice messages", me.volume == 0 ? "Loud" : me.volume == 1 ? "Middle" : "Quiet", VOLUME);
  row("Show me nearby", me.visible ? "People in range can find you" : "Only friends know you are here", me.visible ? "On" : "Off", VISIBLE);
  row("Pass on for others", me.relay == 2 ? "Never sleeps, uses more battery" : me.relay ? "Helps messages reach further" : "Only your own messages", me.relay == 2 ? "Always" : me.relay ? "On" : "Off", RELAY);
  if (!me.nContacts) row("Your number", me.checking() ? "Asking nearby if it is free..." : "Fixed once you add a friend", "Change", OPENNUM);
  scrollMax = y + scroll - H; g.unclip();
}
// ------------------------------------------------------------------ map
void Ui::centre(const Fix& f) { double la = f.lat * 1.7453292519943295e-9; mx = f.lon / 3.6e9 + .5; my = .5 - log(tan(la) + 1 / cos(la)) / 6.283185307179586; }
void Ui::goTo(double la, double lo, int z) { Fix f; f.lat = (int32_t)(la * 1e7); f.lon = (int32_t)(lo * 1e7); centre(f); mz = z; }
const uint8_t* Ui::tile(int z, int x, int y) {
  int n = 1 << z; if (y < 0 || y >= n) return nullptr; x &= n - 1; Slot* s = nullptr;
  for (Slot& k : slot) if (k.ok && k.z == z && k.x == x && k.y == y) { k.used = ++useN; return k.d; }
  for (Miss& m : miss) if (m.z == z && m.x == x && m.y == y) return nullptr;
  for (Slot& k : slot) if (!s || k.used < s->used) s = &k;
  if (!s->d && !(s->d = (uint8_t*)malloc(TILE))) return nullptr;
  s->ok = io.readTile(z, x, y, s->d); s->z = z; s->x = x; s->y = y; if (s->ok) { s->used = ++useN; return s->d; } s->used = 0; miss[missN] = {z, x, y}; missN = (missN + 1) % 48; return nullptr;
}
void Ui::mapTiles(int h) {
  double s = 256.0 * (1 << mz); int ox = (int)floor(mx * s) - W / 2, oy = (int)floor(my * s) - h / 2;
  for (int ty = oy >> 8; ty <= (oy + h - 1) >> 8; ty++) for (int tx = ox >> 8; tx <= (ox + W - 1) >> 8; tx++) {
    int x0 = tx * 256 - ox, y0 = ty * 256 - oy, up = 0; const uint8_t* t = nullptr; for (; up < 5 && mz - up >= 0; up++) if ((t = tile(mz - up, tx >> up, ty >> up))) break;   // no tile at this zoom: enlarge a coarser one
    int bx = (tx & ((1 << up) - 1)) << 8, by = (ty & ((1 << up) - 1)) << 8; const uint16_t* pal = (const uint16_t*)t;
    for (int j = y0 < 0 ? -y0 : 0; j < 256 && y0 + j < h; j++) { uint16_t* d = g.px + (y0 + j) * W; const uint8_t* r = t ? t + 512 + ((by + j) >> up) * 256 : nullptr; int a = x0 < 0 ? -x0 : 0, e = x0 + 256 > W ? W - x0 : 256; for (int i = a; i < e; i++) d[x0 + i] = r ? pal[r[(bx + i) >> up]] : (i & 63) && (j & 63) ? LAND : rgb(0xD8D4C8); }
  }
}
void Ui::map() {
  int h = H - BAR; if (follow && me.fix.ok) centre(me.fix); else if (!placed && !me.fix.ok) for (int i = 0; i < me.nContacts; i++) if (me.contacts[i].pos.ok) { centre(me.contacts[i].pos); break; } placed = true;
  double kx = mx, ky = my, s = 256.0 * (1 << mz); g.clip(0, 0, W, h); mapTiles(h); scrollMax = 0;
  auto at = [&](const Fix& f, float& x, float& y) { centre(f); x = (mx - kx) * s + W / 2; y = (my - ky) * s + h / 2; mx = kx; my = ky; };
  float x, y; int live = 0; if (me.fix.ok) { at(me.fix, x, y); g.disc(x, y, 11, rgb(0xFFFFFF)); g.disc(x, y, 8, BLUE); }
  for (int i = 0; i < me.nContacts; i++) { Contact& c = me.contacts[i]; if (!c.pos.ok) continue; live += c.live; at(c.pos, x, y); int low = h - (pick ? 100 : 20); bool off = x < 20 || y < 70 || x > W - 20 || y > low; if (off) { x = x < 20 ? 20 : x > W - 20 ? W - 20 : x; y = y < 70 ? 70 : y > low ? low : y; }
    bool p = pick == c.number; g.disc(x, y, p ? 20 : 17, p ? HOT : BG); face(x, y, off ? 11 : 15, c); if (!c.live) g.line(x - 11, y + 11, x + 11, y - 11, 2.5f, BG); hit((int)x - 22, (int)y - 22, 44, 44, PICK, c.number); }
  auto ctl = [&](int cy, Act a) { g.round(W - 64, cy, 56, 54, 14, BG); hit(W - 68, cy - 2, 68, 58, a); return cy + 27; }; float cx = W - 36; int base = pick ? h - 312 : h - 238; int c1 = ctl(base, ZIN), c2 = ctl(base + 58, ZOUT), c3 = ctl(base + 116, LOCATE), c4 = ctl(base + 174, FIT);      // big enough for gloves
  g.line(cx - 10, c1, cx + 10, c1, 3, INK); g.line(cx, c1 - 10, cx, c1 + 10, 3, INK); g.line(cx - 10, c2, cx + 10, c2, 3, INK); g.disc(cx, c3, 9, follow ? BLUE : INK); g.disc(cx, c3, 6.4f, BG); g.disc(cx, c3, 3.4f, follow ? BLUE : INK); g.disc(cx - 7, c4 - 6, 4, INK); g.disc(cx + 7, c4 - 2, 4, INK); g.disc(cx - 1, c4 + 8, 4, INK);
  char b[64]; if (!me.fix.ok) snprintf(b, 64, "Searching for GPS"); else if (live) snprintf(b, 64, live == 1 ? "1 friend live" : "%d friends live", live); else snprintf(b, 64, "Nobody is sharing"); int bw = widthOf(b, B16) + 28; g.round(10, 10, bw, 34, 17, BG); g.text(24, 18, b, B16, INK);
  if (int k = me.sharingWith()) { snprintf(b, 64, "You share with %d", k); int w2 = widthOf(b, F13) + 24; g.round(10, 50, w2, 26, 13, HOT); g.text(22, 55, b, F13, ONHOT); }
  if (Contact* c = pick ? me.find(pick) : nullptr) { int y0 = h - 76; g.round(10, y0, W - 20, 66, 16, BG); face(44, y0 + 33, 20, *c); g.text(76, y0 + 12, titled(*c).s, B16, INK, 130); char q[24], a[24]; away(*c, q, 24); ago(hal.ms() - c->posAt, a, 24); snprintf(b, 64, "%s, %s", q, a); g.text(76, y0 + 36, b, F13, c->live ? GOOD : DIM, 160); hit(10, y0, W - 100, 66, OPENCONTACT, pick); button(W - 92, y0 + 11, 72, "Chat", OPENCHAT, pick); } else pick = 0;
  g.text(6, h - (pick ? 92 : 16), "\xC2\xA9 OpenStreetMap", F13, rgb(0x55524A)); g.unclip(); tabs();
}
bool Ui::draw() {
  uint32_t now = hal.ms(); if (!me.ready() && page != SETUP && page != OWNNUM) { page = SETUP; edit[0] = 0; shift = true; dirty = true; } if (me.ready() && page == SETUP) { page = tab = CHATS; dirty = true; }     // named on the phone
  if (down && !drag && pressed >= 0 && pressed < nHits && hits[pressed].act == BACKSP && now - heldAt >= (held ? 80u : 500u)) { held = true; heldAt = now; doit(BACKSP, 0); }
  int un = waiting(); if (un > unreadWas) io.buzz(); unreadWas = un;
  if (sure && now - sureAt > 4000) { sure = false; dirty = true; }
  if (me.changed != seen) { seen = me.changed; dirty = true; } if (now - drawnAt > 5000) dirty = true;
  if (!dirty) return false; dirty = false; drawnAt = now; int keep = pressed; Hit kept = keep >= 0 ? hits[keep] : Hit{0, 0, 0, 0, 0, 0}; nHits = 0; g.unclip(); if (page != MAP) g.rect(0, 0, W, H, BG);
  if (code >= 0) {
    g.rect(0, 0, W, H, BG); char b[12]; snprintf(b, sizeof b, "%03d %03d", code / 1000, code % 1000); const char* a = "Connect a phone"; g.text((W - widthOf(a, B22)) / 2, 130, a, B22, INK); g.text((W - widthOf(b, B34)) / 2, 205, b, B34, HOT);
    wrap(40, 285, 240, "Type this code on your phone. If you are not connecting one, ignore it.", F16, DIM, true); return true;
  }
  if (keep >= 0) { hits[71] = kept; pressed = 71; } if (page == SETUP || page == NAME || page == ADD || page == OWNNUM || page == CONTACT || page == SHARE || page == QUICKP) scrollMax = 0;
  switch (page) { case SETUP: setup(); break; case OWNNUM: ownNumber(); break; case CHATS: chats(); break; case FRIENDSP: friends(); break; case MAP: map(); break; case ME: mePage(); break; case CHAT: chat(); break; case CONTACT: contact(); break; case ADD: add(); break; case NAME: nameIt(); break; case NEARBYP: nearbyPage(); break; case SHARE: sharePage(); break; case SETTINGS: settingsPage(); break; case QUICKP: quickPage(); break; }
  if (banner[0]) { uint16_t c = bannerKind == 0 ? HOT : bannerKind == 1 ? GOOD : CARD2; g.rect(0, 0, W, TOP - 4, c); g.text((W - widthOf(banner, B16)) / 2, 15, banner, B16, bannerKind == 2 ? INK : ONHOT, W); }
  if (scrollMax < 0) scrollMax = 0; if (scroll > scrollMax) { scroll = scrollMax; dirty = true; }
  if (keep >= 0) { pressed = -1; for (int i = nHits - 1; i >= 0; i--) if (hits[i].act == kept.act && hits[i].arg == kept.arg) { pressed = i; break; } }
  return true;
}
