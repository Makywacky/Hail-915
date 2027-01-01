#include "ui.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
using namespace msg;
static constexpr uint16_t BLUE = rgb(0x3E9BFF), LAND = rgb(0xE9E6DD), FACEINK = rgb(0x121514);
static const uint16_t FACES[] = {rgb(0xE8B04B), rgb(0x6FB7E9), rgb(0xE58BA4), rgb(0x8FCB7A), rgb(0xB49AE8), rgb(0x5FC7BC), rgb(0xE99267), rgb(0xC9CF6A)};
static const char* const QUICKS[] = {"OK", "Yes", "No", "On my way", "Where are you?", "Wait for me", "I made it", "Heading back", "I need help"}; static constexpr int NQUICK = 9;      // ready-made texts
static constexpr int TOP = 52;                           // the same as TOPH

void Ui::hit(int x, int y, int w, int h, Act a, int32_t arg) {
  int x1 = x + w, y1 = y + h; if (x < g.cx0) x = g.cx0; if (y < g.cy0) y = g.cy0; if (x1 > g.cx1) x1 = g.cx1; if (y1 > g.cy1) y1 = g.cy1;
  if (nHits < 72 && x1 > x && y1 > y) hits[nHits++] = {(int16_t)x, (int16_t)y, (int16_t)(x1 - x), (int16_t)(y1 - y), (uint8_t)a, arg};
}
void Ui::touch(int kind, int x, int y) {
  unseen = false; noticed(); const uint32_t now = hal.ms(); if (cover) { if (kind == 0) { onCover = lamp && y >= H - 96 ? 2 : 1; dirty = true; } if (kind == 2) { onCover = 0; if (lamp && y >= H - 96) { cover = down = false; dirty = true; } else torchOff(); } return; }
  if (kind == 0) {
    if (sheet == GLIDE) { if (!edgeTo) return; edge = edgeTo; sheet = OPEN; }      // tapped before it had quite arrived
    const bool rolling = speed != 0; down = true; drag = false; downX = lastX = x; downY = lastY = y; pressed = -1; speed = flick = 0; movedAt = now; pull = sheet == SHUT && pullZone(y); for (int i = nHits - 1; i >= 0; i--) { Hit& h = hits[i]; if (x >= h.x && x < h.x + h.w && y >= h.y && y < h.y + h.h) { pressed = i; break; } }
    // just beside a button, as happens with gloves: the nearest one
    if (pressed < 0) { int best = 14; for (int i = nHits - 1; i >= 0; i--) { Hit& h = hits[i]; int dx = x < h.x ? h.x - x : x >= h.x + h.w ? x - h.x - h.w + 1 : 0, dy = y < h.y ? h.y - y : y >= h.y + h.h ? y - h.y - h.h + 1 : 0, d = dx > dy ? dx : dy; if (d < best) { best = d; pressed = i; } } }
    if (rolling && y >= TOPH && y < areaB) pressed = -1;      // this tap only stops the list
    if (pressed >= 0 && look.keyBuzz && !look.quiet && hits[pressed].act != NOTHING) io.click(); if (pressed >= 0 && hits[pressed].act == BRIGHT) { sliding = true; slide(x); }
    heldAt = now; held = false; dirty = true; return; }
  if (!down) return;
  if (kind == 1) {
    uint32_t dt = now - movedAt; if (dt < 8) dt = 8; flick = flick * .5f + (y - lastY) * .5f / dt; if (y != lastY) movedAt = now;
    int dx = abs(x - downX), dy = y - downY;
    if (sliding) { slide(x); lastX = x; lastY = y; return; }
    if (pull && dx > 40) pull = false;
    if (pull && dy > 16 && dy > dx) { pull = false; pressed = -1; startSheet(); sheet = PULL; edge = 0; edgeFrom = 0; grab = 0; }
    else if (sheet == OPEN && dy < -20 && -dy > dx) { sheet = PULL; edgeFrom = SHEET; grab = SHEET - downY; pressed = -1; dirty = true; }
    if (sheet == PULL) { edgeTo = y + grab; if (edgeTo < 0) edgeTo = 0; if (edgeTo > SHEET) edgeTo = SHEET; lastX = x; lastY = y; return; }
    if (sheet != SHUT) { if (pressed >= 0 && dx + abs(dy) > 36) { pressed = -1; dirty = true; } lastX = x; lastY = y; return; }
    int slack = pressed < 0 ? 10 : page == MAP || scrollMax <= 0 ? 36 : 18;                 // a firm press moves a little: that is still a press
    if (!drag && dx + abs(dy) > slack) { drag = true; pressed = -1; dirty = true; }
    if (drag && page == CHAT && !folded && downY < kbTop() - 50 && dx < abs(dy)) { folded = true; if (Contact* c = me.find(who)) folded = c->state == FRIENDS; }      // reading: room for more messages. A tap on the line brings the keys back
    if (drag) {
      if (page == MAP) { double s = 256.0 * (1 << mz); double a, b; toWorld(x - lastX, y - lastY, a, b); mx -= a / s; my -= b / s; follow = false; }
      else if (scrollMax > 0) { scroll -= y - lastY; if (scroll < 0) scroll = 0; if (scroll > scrollMax) scroll = scrollMax; stick = scroll >= scrollMax; }
      dirty = true;
    }
    lastX = x; lastY = y; return;
  }
  down = false; int p = pressed; pressed = -1; dirty = true; if (now - movedAt > 90) flick = 0;
  if (sliding) { sliding = false; return; }
  if (sheet == PULL) { bool go = edgeFrom ? flick > -.25f && edgeTo > SHEET - 90 : flick > .25f || (flick > -.25f && edgeTo > 90); glide(go ? SHEET : 0); return; }
  if (drag && page != MAP && scrollMax > 0 && !look.calm && fabsf(flick) > .15f) { speed = flick < -2.5f ? 2.5f : flick > 2.5f ? -2.5f : -flick; scrollAt = now; }
  if (!drag && !held && p >= 0 && p < nHits) { Hit h = hits[p]; if (h.act != NOTHING) doit((Act)h.act, h.arg); }
}
char* Ui::draftOf(uint32_t w, bool make) { for (Draft& d : draft) if (d.who == w) return d.s; if (!make) return nullptr; for (Draft& d : draft) if (!d.s[0]) { d.who = w; return d.s; } Draft& d = draft[draftN++ % 6]; d.who = w; return d.s; }
void Ui::open(Page p) {
  if (page == CHAT && p != CHAT) { if (char* s = draftOf(who, *edit)) strcpy(s, edit); }      // kept until you come back
  if (page == FIND && p != FIND && me.trial.find) me.trialStop(); menu.on = false; speed = 0; if (p != page) { scroll = 0; stick = p == CHAT; } if (p == MAP && page != MAP && !track.pin) note("Hold the map to drop a pin", 6000); page = p; sure = false; if (p >= CHATS && p <= ME) tab = p; dirty = true; }
void Ui::typed(const char* s) {
  size_t max = page == CHAT ? TEXT_LEN : NAME_LEN, n = strlen(edit);
  if (page == CHAT && *s == ' ' && n > 1 && edit[n - 1] == ' ' && words::letter(edit[n - 2])) { edit[n - 1] = '.'; s = " "; }      // two spaces end a sentence, as on a phone
  if (n + strlen(s) <= max) strcat(edit, s); n = strlen(edit);
  if (!syms) shift = page != CHAT ? *s == ' ' : n > 1 && edit[n - 1] == ' ' && strchr(".!?", edit[n - 2]);
  else if (page == CHAT && *s == ' ') { syms = false; shift = n > 1 && strchr(".!?", edit[n - 2]); }
}
void Ui::doit(Act a, int32_t v) {
  Contact* c = me.find(who); bool wasSure = sure; sure = false;
  switch (a) {
    case KEY: { char b[3]; if (v < 128) { b[0] = v; b[1] = 0; } else { b[0] = 0xC0 | v >> 6; b[1] = 0x80 | (v & 63); b[2] = 0; } typed(b); break; }
    case WORD: if (v < offer.n) {                        // puts it in the place of what was typed of it
      size_t n = strlen(edit); while (n && words::letter(edit[n - 1])) n--; bool capital = shift && !edit[n]; capital |= edit[n] >= 'A' && edit[n] <= 'Z'; char w[words::LONGEST + 2]; strcpy(w, offer.w[v]); if (capital && *w >= 'a' && *w <= 'z') *w -= 32; strcat(w, " ");
      if (n + strlen(w) <= (size_t)TEXT_LEN + 1) { edit[n] = 0; if (n + strlen(w) > (size_t)TEXT_LEN) w[strlen(w) - 1] = 0; strcat(edit, w); shift = syms = false; } } break;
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
    case OPENCHAT: { who = v; char* s = draftOf(who, false); strcpy(edit, s ? s : ""); } shift = !*edit; syms = false; me.markRead(who); folded = false; open(CHAT); break;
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
    case BACK: if (page == CHAT || page == ADD || page == NEARBYP || page == CONTACT) open(page == ADD || page == NEARBYP ? FRIENDSP : tab); else if (page == NAME || page == OWNNUM) { if (page == OWNNUM) dial[0] = 0; open(backTo); } else if (page == SHARE) open(CONTACT); else if (page == QUICKP) open(CHAT); else if (page == SETUP || page == SETTINGS) open(ME); else if (page == TIP) open(TIPS); else if (page == PINP) open(tab == MAP ? MAP : CHAT); else if (page == LOOKP || page == EASY || page == SUNP) open(SETTINGS); else if (page == AIR) open(airFrom); else if (page == TIPS) open(tipsFrom); else if (page == TRIALP || page == FIND) open(CONTACT); else if (page == COMPASSP) { if (turning >= 0) wantTurn = true; if (compassFrom == FIND) doit(OPENFIND, who); else open(compassFrom); } break;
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
    case PICK: pinOpen = false; pick = v; if (Contact* k = me.find(v)) if (k->pos.ok) { centre(k->pos); follow = false; } break;
    case ZIN: if (mz < 17) mz++; break;
    case ZOUT: if (mz > 3) mz--; break;
    case LOCATE: if (follow && me.fix.ok && (facing >= 0 || look.turnMap)) { look.turnMap = !look.turnMap; lookDirty = true; lookAt = hal.ms(); note(look.turnMap ? "The map turns with you" : "North is up", 3000); } else note(!me.fix.ok ? "No GPS position yet" : facing >= 0 ? "Follows you. Again: the map turns with you" : "Follows you", 4000); follow = true; pick = 0; if (mz < 13) mz = 14; break;
    case FIT: {
      double x0 = 2, x1 = -1, y0 = 2, y1 = -1; double kx = mx, ky = my; auto inc = [&](const Fix& f) { centre(f); if (mx < x0) x0 = mx; if (mx > x1) x1 = mx; if (my < y0) y0 = my; if (my > y1) y1 = my; };
      if (me.fix.ok) inc(me.fix); for (int i = 0; i < me.nContacts; i++) if (me.contacts[i].pos.ok) inc(me.contacts[i].pos);
      if (x1 < 0) { mx = kx; my = ky; note("Nobody to show yet", 3000); break; } note("You and your friends", 3000); mx = (x0 + x1) / 2; my = (y0 + y1) / 2; follow = false; for (mz = 16; mz > 3; mz--) { double s = 256.0 * (1 << mz); if ((x1 - x0) * s < W - 110 && (y1 - y0) * s < 230) break; } break; }
    case MYSHARE: { int k = 0; for (int i = 0; i < me.nContacts; i++) if (me.contacts[i].sharing) { k++; who = me.contacts[i].number; } open(k == 1 ? CONTACT : ME); break; }
    case EDITME: strcpy(edit, me.name); shift = false; syms = false; open(SETUP); break;
    case NEWNUM: snprintf(dial, sizeof dial, "%u", (unsigned)(1000000 + hal.rnd() % 9000000) % 10000000u); break;
    case OPENNUM: dial[0] = 0; backTo = page; open(OWNNUM); break;
    case TAKENUM: { uint32_t n = atol(dial); if (n == me.number || me.pickNumber(n)) { dial[0] = 0; open(backTo); } break; }
    case VISIBLE: me.setVisible(!me.visible); break;
    case SET: set(Field(v >> 8), v & 255); break;
    case TILEA: tilePress(v); break;
    case PANEL: startSheet(); edge = 0; glide(SHEET); break;
    case SHUTSHEET: glide(0); break;
    case OPENLOOK: open(LOOKP); break;
    case OPENEASY: open(EASY); break;
    case OPENAIR: airFrom = page; open(AIR); break;
    case OPENSUN: open(SUNP); break;
    case OPENTRIAL: open(TRIALP); break;
    case OPENFIND: if (v) who = v; finder.clear(); findN = 0; if (me.trialStart(who, true)) open(FIND); else { tab = FRIENDSP; open(CONTACT); } break;
    case FINDSOUND: look.noFindSound = !look.noFindSound; lookDirty = true; lookAt = hal.ms(); break;
    case FINDBUZZ: look.noFindBuzz = !look.noFindBuzz; lookDirty = true; lookAt = hal.ms(); break;
    case ASKWHERE: if (me.sendText(who, QUICKS[4])) askedAt = hal.ms() | 1; break;
    case OPENCOMPASS: compassFrom = page == SETTINGS ? SETTINGS : page == FIND ? FIND : ME; open(COMPASSP); break;
    case TURNIT: wantTurn = true; break;
    case TRIALGO: if (me.trial.who == who && !me.trial.find) me.trialStop(); else me.trialStart(who); break;
    case TRIALMAP: if (me.nDots) { Fix f; f.lat = me.dots[me.nDots - 1].lat; f.lon = me.dots[me.nDots - 1].lon; centre(f); placed = true; follow = pinOpen = false; pick = 0; if (mz < 13) mz = 13; open(MAP); } break;
    case TRAIL: look.noTrail = look.noTrail == 0 ? 2 : look.noTrail == 2 ? 1 : 0; lookDirty = true; lookAt = hal.ms(); if (look.noTrail == 1) { track.n = 0; track.step = 20; lastFix.ok = false; trackDirty = true; } break;
    case PINCARD: pinOpen = !pinOpen; break;
    case DROPPIN: track.pin = 0; pinOpen = false; trackDirty = true; break;
    case SENDPIN: snprintf(passOn, sizeof passOn, "Meet here: %.5f, %.5f", track.pinLat / 1e7, track.pinLon / 1e7); open(PINP); break;
    case PINTO: if (v) { if (me.sendText(v, passOn)) doit(OPENCHAT, v); } else { for (int i = 0; i < me.nContacts; i++) if (me.contacts[i].state == FRIENDS) me.sendText(me.contacts[i].number, passOn); open(CHATS); } break;
    case PASSON: if (int i = menuAt(); i >= 0) { strcpy(passOn, me.messages[i].text); open(PINP); } break;
    case AGAIN: if (int i = menuAt(); i >= 0) { const char* m = me.messages[i].text; size_t k = strlen(edit); if (k && k + 1 + strlen(m) <= TEXT_LEN) { edit[k] = ' '; strcpy(edit + k + 1, m); } else if (!k) strcpy(edit, m); shift = false; } menu.on = folded = false; break;
    case FORGET: if (wasSure) { me.forget(menuAt()); menu.on = false; } else { sure = true; sureAt = hal.ms(); } break;
    case BUBBLE: if (menuAt() == v) menu.on = false; else openMenu(v); break;      // a tap does the same as holding: nobody would guess that
    case SHUTMENU: menu.on = false; break;
    case SHOWPIN: { Fix f; if (v >= 0 && v < me.nMessages && placeIn(me.messages[v].text, f)) { track.pin = 1; track.pinLat = f.lat; track.pinLon = f.lon; trackDirty = true; pinOpen = true; pick = 0; follow = false; placed = true; open(MAP); centre(f); if (mz < 14) mz = 14; } } break;
    case OPENTIPS: if (page != TIPS && page != TIP) tipsFrom = page == FRIENDSP ? FRIENDSP : SETTINGS; open(TIPS); break;
    case UNFOLD: folded = false; stick = true; break;
    case OPENTIP: tipN = v; open(TIP); break;
    default: break;
  }
  if (sheet == OPEN && (a == OPENSET || a == OPENTIPS)) { sheetStale = true; glide(0); }
  dirty = true;
}
// ------------------------------------------------------------------ pieces
void Ui::tint(int x, int y, int w, int h, int r) {
  if (r > w / 2) r = w / 2; if (r > h / 2) r = h / 2;
  auto light = [](uint16_t c) { return 2 * (c >> 11) + 2 * (c >> 5 & 63) + (c & 31); }; const int ink = light(INK), bg = light(BG); auto nearInk = [&](uint16_t c) { int v = light(c); return abs(v - ink) < abs(v - bg); };
  for (int j = 0; j < h; j++) { int k = j < r ? r - j : j >= h - r ? r - (h - 1 - j) : 0, in = k ? r - (int)sqrtf((float)r * r - (k - .5f) * (k - .5f)) : 0, yy = y + j; if (yy < 0 || yy >= H) continue; uint16_t* q = g.px + yy * W; for (int i = x + in; i < x + w - in; i++) if (i >= 0 && i < W) q[i] = mix(q[i], nearInk(q[i]) ? BG : INK, 6); }
}
bool Ui::button(int x, int y, int w, const char* s, Act a, int32_t arg, int st) {   // 0 main, 1 quiet, 2 red text
  bool p = downX > x - 15 && downX < x + w + 15 && downY > y - 15 && downY < y + 59 && isDown(a, arg);      // a tab can do the same as a button
  g.round(x, y, w, 44, rad(12), p ? (st ? mix(CARD2, INK, 5) : mix(HOT, BG, 8)) : st ? CARD2 : HOT); mid(x + 5, y, w - 10, 44, s, B16, st == 0 ? ONHOT : st == 2 ? BAD : INK); hit(x, y, w, 44, a, arg); return p;
}
void Ui::chevron(int x, int y, bool l, uint16_t c) { float a = l ? x + 8 : x, b = l ? x : x + 8; g.line(a, y - 8, b, y, 2.4f, c); g.line(b, y, a, y + 8, 2.4f, c); }
void Ui::tick(int x, int y, uint16_t c) { g.line(x, y, x + 3, y + 4, 1.8f, c); g.line(x + 3, y + 4, x + 10, y - 4, 1.8f, c); }
void Ui::header(const char* title, bool back) {
  g.round(W / 2 - 18, 4, 36, 4, 2, CARD2); int x = 16; if (back) { chevron(16, 27, true, INK); hit(0, 0, 56, TOP, BACK); x = 42; }
  char b[16]; snprintf(b, 16, "%d%%", battery); int bw = battery ? widthOf(b, F13) : 0; { int w = W - x - 24 - bw - (back ? 0 : 30); const Font& f = fit(title, B22, w); g.text(x, (TOP - f.line) / 2 + 2, title, f, INK, w); }
  if (battery) g.text(W - 16 - bw, 28 - S() / 2, b, F13, charging ? GOOD : battery < 15 ? BAD : DIM);
  hit(W - 80, 0, 80, TOP, PANEL);
  if (!back) { int gx = W - 28 - bw; char t[12]; if (clockText(hal.epoch(), t)) { int tw = widthOf(t, F13); if (16 + widthOf(title, B22) + 14 < gx - 14 - tw) g.text(gx - 14 - tw, 28 - S() / 2, t, F13, INK); } uint16_t c = me.fix.ok ? GOOD : CARD2; g.disc(gx, 27, 5, c); g.disc(gx, 27, 2, BG); }     // GPS light
}
void Ui::tabs() {
  static const char* n[] = {"Chats", "Friends", "Map", "Me"}; g.rect(0, H - BAR, W, BAR, CARD); int un = 0, rq = 0;
  for (int i = 0; i < me.nContacts; i++) { un += me.contacts[i].unread; rq += me.contacts[i].state == ASKS_ME; }
  for (int i = 0; i < 4; i++) {
    int cx = 40 + i * 80; bool on = tab == CHATS + i; uint16_t c = on ? HOT : DIM; int y = H - BAR + 19 - look.size;
    if (i == 0) { g.round(cx - 11, y - 9, 22, 16, 5, c); g.line(cx - 4, y + 6, cx - 7, y + 10, 4, c); }
    if (i == 1) { g.disc(cx, y - 5, 5, c); g.clip(0, 0, W, y + 10); g.disc(cx, y + 12, 10, c); g.unclip(); }
    if (i == 2) { g.disc(cx, y - 3, 7, c); for (int k = 0; k < 8; k++) g.line(cx - 5 + k * .6f, y + k, cx + 5 - k * .6f, y + k, 1.4f, c); g.disc(cx, y - 3, 2.6f, CARD); }
    if (i == 3) { g.round(cx - 7, y - 10, 14, 21, 3, c); g.rect(cx - 5, y - 7, 10, 12, CARD); }
    mid(cx - 39, H - S() - 5, 78, S(), n[i], F13, c);
    if (int k = i == 0 ? un : i == 1 ? rq : 0) { char b[8]; snprintf(b, 8, "%d", k); g.disc(cx + 14, y - 8, 9, BAD); mid(cx + 5, y - 17, 18, 17, b, FAMILIES[look.family].b[0], BG); }
    hit(i * 80, H - BAR, 80, BAR, TAB, CHATS + i);
  }
}
void Ui::keyboard(const char* done, bool can) {
  static const char *A[] = {"qwertyuiop", "asdfghjkl", "zxcvbnm"}, *S_[] = {"1234567890", "@#&-+()/:", ",?!'\";_"};
  int y = kbTop(); g.rect(0, y, W, H - y, CARD);
  auto key = [&](int x, int yy, int w, const char* s, Act a, int32_t v, uint16_t bg, uint16_t fg) { bool p = isDown(a, v); g.round(x + 2, yy + 3, w - 4, 38, rad(7), p ? HOT : bg); mid(x + 3, yy + 3, w - 6, 38, s, strlen(s) > 1 ? (const Font&)F13 : w > 40 ? (const Font&)B22 : (const Font&)B16, p ? ONHOT : fg); hit(x, yy, w, 44, a, v); };
  char s[2] = {0};
  if (look.bigKeys) {                                    // a to z in rows of seven: half as wide again, for gloves and for whoever does not type often
    static const char B[] = "abcdefghijklmnopqrstuvwxyz", N[] = "1234567890@#&-+()/:,?!'\";_"; const char* k = syms ? N : B; int n = strlen(k); constexpr int KW = 45;
    for (int i = 0; i < n; i++) { s[0] = k[i]; if (!syms && shift) s[0] -= 32; key(2 + i % 7 * KW, y + 2 + i / 7 * 44, KW, s, KEY, s[0], CARD2, INK); }
    if (!syms) key(2 + 5 * KW, y + 134, 2 * KW, shift ? "ABC" : "abc", SHIFT, 0, shift ? DIM : CARD, shift ? BG : INK); else key(2 + 6 * KW, y + 134, KW, "\xC3\xA9", KEY, 0xE9, CARD2, INK);
    y += 178; key(0, y, 48, syms ? "abc" : "123", SYMS, 0, CARD, INK); key(48, y, 84, "space", KEY, ' ', CARD2, DIM); key(132, y, 40, ".", KEY, '.', CARD2, INK); key(172, y, 56, "del", BACKSP, 0, CARD, INK);
  } else {
    const char** R = syms ? S_ : A;
    for (int r = 0; r < 3; r++) { int n = strlen(R[r]), x = (W - n * 32) / 2; for (int i = 0; i < n; i++) { s[0] = R[r][i]; if (!syms && shift) s[0] -= 32; key(x + i * 32, y + 2 + r * 44, 32, s, KEY, s[0], CARD2, INK); } }
    if (!syms) key(0, y + 90, 46, shift ? "ABC" : "abc", SHIFT, 0, shift ? DIM : CARD, shift ? BG : INK); else key(0, y + 90, 46, "\xC3\xA9", KEY, 0xE9, CARD2, INK);
    key(W - 46, y + 90, 46, "del", BACKSP, 0, CARD, INK); y += 134;
    key(0, y, 54, syms ? "abc" : "123", SYMS, 0, CARD, INK); key(54, y, 150, "space", KEY, ' ', CARD2, DIM); key(204, y, 32, ".", KEY, '.', CARD2, INK);
  }
  int x = look.bigKeys ? 230 : 238; g.round(x, y + 3, W - x - 2, 38, rad(7), can ? HOT : CARD2); mid(x, y + 3, W - x - 2, 38, done, B16, can ? ONHOT : DIM); hit(x - 2, y, W - x + 2, 44, can ? (page == CHAT ? SENDT : DONE) : NOTHING);
}
void Ui::field(int x, int y, int w, const char* hint) {
  int ty = y + (44 - L()) / 2 + 1; g.round(x, y, w, 44, rad(12), CARD); g.clip(x + 12, y, w - 24, 44); int tw = widthOf(edit, F16), tx = x + 13 - (tw > w - 32 ? tw - w + 32 : 0);
  if (*edit) g.text(tx, ty, edit, F16, INK); else g.text(x + 18, ty, hint, F16, DIM); g.rect(tx + tw + 1, y + 12, 2, 20, HOT); g.unclip();
}
void Ui::face(float x, float y, float r, const Contact& c) {
  g.disc(x, y, r, FACES[c.number % 8]); const char* s = c.name; char b[3] = {0}; if (*s) { b[0] = *s; if ((uint8_t)*s >= 0xC0) b[1] = s[1]; if (b[0] >= 'a' && b[0] <= 'z') b[0] -= 32; } else b[0] = '#';
  const Font& f = FAMILIES[look.family].b[r > 25 ? 5 : r > 16 ? 3 : 1]; g.text((int)(x - widthOf(b, f) / 2.f + .5f), (int)(y - f.base * .62f + .5f), b, f, FACEINK);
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
void Ui::empty(const char* a, const char* b, int y) { mid(8, y - 2, W - 16, L(), a, B16, INK); int h = 0, w; h = wrap(0, 0, 240, b, F16, DIM, false, &w); (void)h; wrap((W - w) / 2, y + L() + 7, 240, b, F16, DIM, true); }
// ------------------------------------------------------------------ pages
void Ui::setup() {
  bool first = !me.ready(); header(first ? "Hail 915" : "Your name", !first); char n[12]; numberText(me.number, n);
  if (first) { g.text(16, 88 - L() - 1, "Your number", F16, DIM); g.text(16, 88, n, B34, INK); button(218, 84, 86, "Change", OPENNUM, 0, 1); { const char* h = me.numberClash ? "Taken nearby. Pick another." : me.checking() ? "Asking nearby if it is free..." : "Friends add you with this number."; g.text(16, 134, h, fit(h, F16, 288), me.numberClash ? BAD : DIM, 288); } int y = look.bigKeys ? 172 : 180; g.text(16, y, "Your name", F16, DIM); field(16, look.bigKeys ? 206 : 180 + L() + 3, 288, "Type a name"); }
  else { field(16, 72, 288, "Type a name"); wrap(16, 130, 288, "Friends who have not renamed you see this name.", F16, DIM, true); }
  keyboard(first ? "Start" : "Save", *edit);
}
Ui::Title Ui::titled(const Contact& c) { Title t; if (c.name[0]) snprintf(t.s, sizeof t.s, "%s", c.name); else numberText(c.real, t.s); return t; }
void Ui::chats() {
  header("Chats", false); area(LISTH); int y = TOP - scroll, n = 0; uint32_t done[MAX_CONTACTS]; const int rh = 26 + 2 * L(), y2 = 15 + L();
  for (int i = me.nMessages - 1; i >= -me.nContacts; i--) {          // newest talk first, then friends without messages
    uint32_t num = i >= 0 ? me.messages[i].number : me.contacts[-i - 1].number; bool d = false; for (int k = 0; k < n; k++) d |= done[k] == num; Contact* c = me.find(num); if (d || !c || (i < 0 && c->state != FRIENDS)) continue; done[n++] = num; if (y >= TOP + LISTH || y + rh <= TOP) { y += rh; continue; }
    face(38, y + rh / 2, 21, *c); char when[20] = {0};
    if (uint32_t e = i >= 0 ? hal.epoch() : 0) if (uint32_t at = me.messages[i].epoch) if (e >= at && e - at < 4000000) ago((e - at) * 1000, when, 20);
    int ww = widthOf(when, F13); g.text(W - 16 - ww, y + 15, when, F13, DIM); g.text(72, y + 13, titled(*c).s, B16, INK, W - 72 - 24 - ww);
    char* half = c->unread ? nullptr : draftOf(num, false); if (half && *half) { int x = g.text(72, y + y2, "Draft: ", F16, HOT); g.text(x, y + y2, half, F16, DIM, W - x - 50); }
    else if (i >= 0) { Message& m = me.messages[i]; int x = 72; if (m.state != INCOMING) { int ty = y + y2 + L() / 2; if (m.state == DELIVERED) tick(72, ty, GOOD); else { g.disc(77, ty - 1, 4, DIM); g.disc(77, ty - 1, 2.4f, BG); } x = 90; } g.text(x, y + y2, m.shown(), F16, c->unread ? INK : DIM, W - x - 50); }
    else g.text(72, y + y2, "Say hello", F16, DIM);
    if (c->unread) { char b[6]; snprintf(b, 6, "%d", c->unread); int r = S() / 2 + 3; g.disc(W - 28, y + y2 + L() / 2, r, HOT); mid(W - 48, y + y2 + (L() - S()) / 2, 40, S(), b, F13, ONHOT); }
    g.rect(72, y + rh - 1, W - 72, 1, CARD); hit(0, y, W, rh, OPENCHAT, num); y += rh;
  }
  scrollMax = y + scroll - TOP - LISTH; if (n && n < 4) { button(70, y + 18, 180, "Add a friend", TAB, FRIENDSP, 1); scrollMax += 76; } g.unclip(); if (!n) { empty("No chats yet", "Add a friend by number, or find people nearby.", 160); button(70, 270, 180, "Add a friend", TAB, FRIENDSP); } tabs();
}
void Ui::friends() {
  header("Friends", false); area(LISTH); int y = TOP - scroll; char b[40]; const int rh = 26 + L() + S(), y2 = 13 + L();
  button(16, y + 4, 140, "Add a friend", OPENADD); button(164, y + 4, 140, "Find nearby", OPENNEARBY, 0, 1); y += 60;
  for (int pass = 0; pass < 2; pass++) for (int i = 0; i < me.nContacts; i++) {
    Contact& c = me.contacts[i]; if ((c.state == ASKS_ME) != (pass == 0)) continue; numberText(c.real, b);
    if (pass == 0) { int hh = 74 + L() + S(); g.round(12, y, W - 24, hh, rad(14), CARD); face(44, y + 12 + (L() + S()) / 2, 20, c); g.text(76, y + 12, c.name[0] ? c.name : "No name", B16, INK, 210); const char* q = me.twin(c) ? "On your list too" : "Wants to add you"; snprintf(b + 8, 30, "  %s", q); g.text(76, y + 13 + L(), b, fit(b, F13, 224), DIM, 224); button(24, y + 22 + L() + S(), 132, "Accept", ACCEPTA, c.number); button(164, y + 22 + L() + S(), 132, "Decline", DECLINE, c.number, 1); y += hh + 10; continue; }
    if (y >= TOP + LISTH || y + rh <= TOP) { y += rh; continue; }
    face(38, y + rh / 2, 20, c); g.text(72, y + 11, c.name[0] ? c.name : b, B16, INK, 210); uint16_t col = DIM; char s[44];
    if (c.state == ASKED) snprintf(s, 44, "Request sent"); else if (c.state == NONE) snprintf(s, 44, "Not connected"); else if (c.calling) snprintf(s, 44, "Connecting..."); else if (c.asleep) snprintf(s, 44, "In standby"); else if (c.live) { char q[24]; away(c, q, 24); if (c.hops) snprintf(s, 44, "Live: %s, over %d", q, c.hops); else snprintf(s, 44, "Live: %s", q); col = GOOD; } else if (c.lastSeen()) { char q[24]; ago(hal.ms() - c.lastSeen(), q, 24); if (c.hops) snprintf(s, 44, "Over %d others, %s", c.hops, q); else snprintf(s, 44, "Heard %s", q); } else snprintf(s, 44, "Not heard yet");
    g.text(72, y + y2, s, fit(s, F13, 214), col, 214); chevron(W - 26, y + rh / 2, false, DIM); g.rect(72, y + rh - 1, W - 72, 1, CARD); hit(0, y, W, rh, OPENCONTACT, c.number); y += rh;
  }
  scrollMax = y + scroll - TOP - LISTH; g.unclip(); if (!me.nContacts) { numberText(me.number, b); const char* q = "Type a friend's number, or give them yours:"; const int top_ = look.size > 1 ? 130 : 170, k = top_ + L() + 17 + wrap(0, 0, 240, q, F16, DIM, false); empty("Nobody here yet", q, top_); g.text((W - widthOf(b, B34)) / 2, k, b, B34, INK); button(70, k + B34.p->line + 14, 180, "How it works", OPENTIPS, 0, 1); } tabs();
}
void Ui::keypad() {                              // what is typed so far, and the keys
  size_t l = strlen(dial); char b[12] = "___-____"; for (size_t i = 0; i < l; i++) b[i < 3 ? i : i + 1] = dial[i]; int x = (W - 7 * 21 - 16) / 2;
  for (int i = 0; i < 8; i++) { char s[2] = {b[i], 0}; g.text(x + (i == 3 ? 3 : 0), 72, i == 3 ? "-" : s, B34, i == 3 || b[i] == '_' ? DIM : INK); x += i == 3 ? 20 : 21; }
  static const char* K[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "", "0", "del"};
  for (int i = 0; i < 12; i++) if (*K[i]) { int kx = 34 + (i % 3) * 88, ky = 130 + (i / 3) * 62, v = i == 11 ? -1 : i == 10 ? 0 : i + 1; bool p = isDown(DIGIT, v); g.round(kx, ky, 76, 52, rad(14), p ? HOT : CARD); mid(kx, ky, 76, 52, K[i], i == 11 ? B16 : B22, p ? ONHOT : INK); hit(kx, ky, 76, 52, DIGIT, v); }
}
void Ui::add() {
  header("Add a friend", true); keypad(); uint32_t n = atol(dial); size_t l = strlen(dial);
  Contact* c = me.findReal(n); const char* why = n == me.number ? "That is your own number" : c && (c->state == FRIENDS) ? "Already your friend" : nullptr;
  if (l == 7 && !why) button(34, 394, 252, "Next", ADDNEXT); else { g.round(34, 394, 252, 44, rad(12), CARD); mid(40, 394, 240, 44, why && l == 7 ? why : "Next", B16, DIM); }
}
void Ui::ownNumber() {
  header("Pick your number", true); keypad(); bool full = strlen(dial) == 7, good = full && Node::goodNumber(atol(dial)); button(34, 394, 122, "Random", NEWNUM, 0, 1);
  if (good) button(164, 394, 122, "Use it", TAKENUM); else { g.round(164, 394, 122, 44, rad(12), CARD); mid(168, 394, 114, 44, full ? "Not with 0" : "Use it", B16, DIM); }
}
void Ui::nameIt() {
  Contact* c = me.find(who); bool a = backTo == ADD; header(a ? "Name them" : "Rename", true); char b[12]; numberText(a ? atol(dial) : c ? c->real : who, b); g.text(16, 60, b, F16, DIM); field(16, 66 + L(), 288, "Name"); wrap(16, 120 + L(), 288, a ? "Leave it empty to use the name they chose." : "Only you see this name.", F16, DIM, true); keyboard(a ? "Ask" : "Save", a || *edit);
}
void Ui::nearbyPage() {
  header("Nearby", true); area(H - TOP); int y = TOP - scroll; if (!me.nNearby) empty("Listening...", "People in range who are visible show up here.", 170); const int rh = 26 + L() + S();
  for (int i = 0; i < me.nNearby; i++) { Nearby& n = me.nearby[i]; Contact t; t.number = n.number; strcpy(t.name, n.name); Contact* c = me.findReal(n.number); char b[40]; numberText(n.number, b); face(38, y + rh / 2, 20, t); g.text(72, y + 11, n.name, B16, INK, 145); snprintf(b + 8, 30, "  %d dBm", n.rssi); g.text(72, y + 13 + L(), b, fit(b, F13, 145), DIM, 145);
    const char* s = c && c->state == FRIENDS ? "Friend" : c && c->state == ASKED ? "Asked" : nullptr; if (s) g.text(W - 16 - widthOf(s, F13), y + (rh - S()) / 2, s, F13, *s == 'F' ? GOOD : DIM); else button(W - 96, y + rh / 2 - 22, 80, c && c->state == ASKS_ME ? "Accept" : "Add", ASKNEAR, n.number); y += rh; }
  scrollMax = y + scroll - H + 60; g.unclip(); g.rect(0, H - 60, W, 60, BG); button(16, H - 54, 288, "Look again", SEARCH, 0, 1);
}
void Ui::contact() {
  Contact* c = me.find(who); if (!c) { open(FRIENDSP); friends(); return; } char b[64]; numberText(c->real, b); header("Contact", true);
  area(H - TOP - 68); const int y0 = TOP - scroll; face(52, y0 + 40, 30, *c); { const char* s = c->name[0] ? c->name : "No name"; const Font& f = fit(s, B22, 206); g.text(98, y0 + 44 - f.line, s, f, INK, 206); } g.text(98, y0 + 46, b, F16, DIM); int y = y0 + 88;
  if (c->state == ASKS_ME) { y += wrap(16, y, 288, "Wants to be friends. Friends can write to you and share where they are.", F16, INK, true) + 10; if (me.twin(*c)) y += wrap(16, y, 288, "Someone else on your list has this number too, with another key. This is a different Hail, or theirs was reset. Compare the code after you accept.", F13, HOT, true) + 10; button(16, y, 140, "Accept", ACCEPTA, who); button(164, y, 140, "Decline", DECLINE, who, 1); scrollMax = y + 60 + scroll - (H - 68); g.unclip(); return; }
  if (c->state == FRIENDS) {
    button(16, y, 288, "Message", OPENCHAT, who); y += 54;
    if (c->sharing) { button(16, y, 288, "Stop sharing my location", STOPA, who, 1); char q[60]; if (c->shareUntil) snprintf(q, 60, "They see where you are for %u more min", (unsigned)((c->shareUntil - hal.ms() + 59999) / 60000)); else snprintf(q, 60, "They see where you are until you stop"); y += 50; y += wrap(16, y, 288, q, F13, HOT, true) + 11; }
    else { button(16, y, 288, "Share my location", SHAREA, 0, 1); y += 54; }
    if (c->k.ready) { button(16, y, c->pos.ok ? 140 : 288, "Find them", OPENFIND, 0, 1); if (!c->pos.ok) y += 54; }
    if (c->pos.ok) { button(c->k.ready ? 164 : 16, y, c->k.ready ? 140 : 288, c->k.ready ? "On the map" : "Show on the map", ONMAP, 0, 1); y += 54; char q[24], a[24]; away(*c, q, 24); ago(hal.ms() - c->posAt, a, 24); snprintf(b, 64, "%s, %s", q, a); g.text(16, y, b, fit(b, F16, 288), INK, 288); y += L() + 5; }
    if (c->hops && c->lastSeen()) { char a[24]; ago(hal.ms() - c->meshAt, a, 24); if (c->hops == 1) snprintf(b, 64, "Through 1 other Hail, %s", a); else snprintf(b, 64, "Through %d other Hails, %s", c->hops, a); g.text(16, y, b, fit(b, F16, 288), DIM, 288); } else if (c->heard) { char a[24]; ago(hal.ms() - c->heardAt, a, 24); snprintf(b, 64, "%s signal, %s", c->rssi > -100 ? "Strong" : c->rssi > -115 ? "Good" : c->rssi > -125 ? "Weak" : "Very weak", a); g.text(16, y, b, fit(b, F16, 288), DIM, 288); } else g.text(16, y, "Not heard since switched on", F16, DIM);
    y += L() + 5; if (!c->k.ready) g.text(16, y, "Agreeing on the encryption...", F13, DIM);
    else { const char* q = c->k.checked ? "Compared" : "Same on their Hail? Tap"; bool two = look.size > 0 || widthOf(q, F13) > 160; int hh = two ? L() + S() + 16 : 36; g.round(16, y, 288, hh, rad(12), CARD); snprintf(b, 64, "Code %03u %03u", (unsigned)(c->k.code / 1000), (unsigned)(c->k.code % 1000)); g.text(28, y + 8, b, F16, INK); g.text(two ? 28 : 292 - widthOf(q, F13), two ? y + 8 + L() : y + 10, q, F13, c->k.checked ? GOOD : HOT); hit(16, y, 288, hh, SAMECODE); y += hh + 8; button(16, y, 288, "Range test", OPENTRIAL, 0, 1); y += 54; }
  } else { wrap(16, y, 288, c->state == ASKED ? "Request sent. It keeps trying until they are in range and accept." : "You are not connected.", F16, DIM, true); if (c->state == NONE) button(16, y + L() + 19, 288, "Ask again", ASKNEAR, who); y += 3 * L() + 30; }
  scrollMax = y + scroll - (H - 68); g.unclip();
  button(16, H - 60, 140, "Rename", RENAME, 0, 1); button(164, H - 60, 140, sure ? "Tap to confirm" : "Remove", REMOVEA, 0, 2);
}
void Ui::sharePage() {
  Contact* c = me.find(who); header("Share location", true); area(H - TOP); int y = TOP + 12 - scroll; char b[80]; snprintf(b, 80, "%s sees you move on their map for:", c ? titled(*c).s : "This friend"); y += wrap(16, y, 288, b, F16, INK, true) + 10;
  static const struct { const char* s; int v; } K[] = {{"15 minutes", 900}, {"1 hour", 3600}, {"8 hours", 28800}, {"Until I stop", 0}}; for (auto& k : K) { button(16, y, 288, k.s, SHAREFOR, k.v, k.v != 900); y += 54; } y += 8;
  y += wrap(16, y, 288, "Encrypted: only the friends you share with can read it.", F16, DIM, true) + 12; if (!me.fix.ok) y += wrap(16, y, 288, "No GPS yet. Sharing starts when it has a position.", F16, HOT, true) + 12;
  scrollMax = y + scroll - H; g.unclip();
}
void Ui::quickPage() {                          // for gloves and in a hurry: one press sends it
  Contact* c = me.find(who); if (!c || c->state != FRIENDS) { open(c ? CHAT : CHATS); dirty = true; return; } char b[64]; snprintf(b, sizeof b, "Send to %s", titled(*c).s); header(b, true);
  auto big = [&](int x, int y, int w, int i) { bool p = isDown(QUICK, i); g.round(x, y, w, 52, rad(12), p ? HOT : CARD2); bool help = i == NQUICK - 1; mid(x + 5, y + (help ? 4 : 0), w - 10, help ? 26 : 52, QUICKS[i], B16, p ? ONHOT : help ? BAD : INK); if (help) mid(x + 5, y + 29, w - 10, 18, "and shares your location for 1 hour", FAMILIES[look.family].r[0], p ? ONHOT : DIM); hit(x, y, w, 52, QUICK, i); };
  for (int i = 0; i < 3; i++) big(12 + i * 101, 62, 94, i); for (int i = 3; i < NQUICK; i++) big(12, 62 + (i - 2) * 59, 296, i);
}
void Ui::openMenu(int i) { if (i < 0 || i >= me.nMessages) return; const Message& m = me.messages[i]; menu.on = true; menu.number = m.number; menu.seq = m.seq; menu.state = m.state; sure = false; dirty = true; }
bool Ui::gap(int i, char* o, size_t n) {
  uint32_t e = hal.epoch(), at = me.messages[i].epoch; if (!e || !at || at > e || e - at > 4000000) return false;
  for (int k = i - 1; k >= 0; k--) if (me.messages[k].number == me.messages[i].number) { if (at - me.messages[k].epoch < 1200) return false; break; }
  if (e - at < 600) return false; ago((e - at) * 1000, o, n); return true;
}
void Ui::offerWords() {
  if (!strcmp(offerFor, edit)) return; strcpy(offerFor, edit); int i = me.nMessages;
  words::choose(edit, [&](int) -> const char* { while (--i >= 0) { Message& m = me.messages[i]; if (m.state != INCOMING && !m.voice()) return m.text; } return nullptr; }, offer, look.bigKeys);
}
int Ui::menuAt() const { for (int i = me.nMessages - 1; menu.on && i >= 0; i--) if (me.messages[i].number == menu.number && me.messages[i].seq == menu.seq && (me.messages[i].state == INCOMING) == (menu.state == INCOMING)) return i; return -1; }
void Ui::menuCard(int i) {                      // takes the place of the keyboard
  const Message& m = me.messages[i]; int y = kbTop() - 50; g.round(0, y, W, H - y + 20, rad(18), CARD); char b[64], q[24], t[12]; uint32_t e = hal.epoch(), ago_ = e && m.epoch && e >= m.epoch ? e - m.epoch : 0; bool when = m.epoch && clockText(m.epoch, t); if (ago_ < 0x3FFFFF) ago(ago_ * 1000, q, 24); else strcpy(q, "long ago");
  const char* s = m.state == INCOMING ? "Came" : m.state == DELIVERED ? "Arrived. Sent" : "Still waiting. Written"; if (when && ago_ < 72000) snprintf(b, 64, "%s at %s", s, t); else if (m.epoch) snprintf(b, 64, "%s %s", s, q); else snprintf(b, 64, "%s", m.state == INCOMING ? "From your friend" : m.state == DELIVERED ? "Arrived" : "Still waiting"); g.text(20, y + 12, b, fit(b, F13, 280), m.state == WAITING ? HOT : DIM, 280); y += S() + 22;
  int h = (H - y - 10) / (m.voice() ? 2 : 4), k = h > 52 ? 46 : h - 6; auto row = [&](const char* n, Act a, int style) { bool p = isDown(a, 0); g.round(12, y, W - 24, k, rad(12), p ? HOT : CARD2); mid(16, y, W - 32, k, n, B16, p ? ONHOT : style == 2 ? BAD : INK); hit(12, y, W - 24, k, a); y += k + 6; };
  if (!m.voice()) { row("Send it on", PASSON, 0); row("Write it again", AGAIN, 0); } row(sure ? "Tap again to delete" : m.state == WAITING ? "Do not send, delete" : "Delete here", FORGET, 2); row("Close", SHUTMENU, 0);
}
void Ui::chat() {
  Contact* c = me.find(who); if (!c) { open(CHATS); chats(); return; } if (c->unread && !unseen) me.markRead(who); { char n[32]; snprintf(n, sizeof n, "%s", c->calling ? "Connecting..." : titled(*c).s); header(n, true); int w = widthOf(n, fit(n, B22, 200)); if (w > 200) w = 200; chevron(42 + w + 10, 28, false, DIM); hit(56, 0, 200, TOP, OPENCONTACT, who); }      // the arrow: there is more about this friend
  int held_ = menuAt(); if (held_ < 0) menu.on = false; bool row = held_ < 0 && *edit && !folded && !look.noWords && c->state == FRIENDS; int bot = (folded && held_ < 0 ? H - 4 : kbTop()) - (row ? 92 : 50); area(bot - TOP); int total = 8; for (int i = 0; i < me.nMessages; i++) if (me.messages[i].number == who) { char q[24]; total += wrap(0, 0, 214, me.messages[i].shown(), F16, INK, false) + 24 + (gap(i, q, 24) ? S() + 7 : 0); }
  // a text that does not arrive: say so, and what helps
  int newest = me.nMessages - 1; while (newest >= 0 && me.messages[newest].number != who) newest--; bool late = false; if (newest >= 0 && me.messages[newest].state == WAITING) { const Message& m = me.messages[newest]; if (waitSeq != m.seq || waitWho != who) { waitSeq = m.seq; waitWho = who; waitAt = hal.ms(); } uint32_t e = hal.epoch(); late = hal.ms() - waitAt > 15000 || (e && m.epoch && e > m.epoch + 15); }
  const char* lateText = look.power ? "Not there yet. It keeps trying by itself." : "Not there yet. Radio power is Low: change"; int lateW = 0, lateH = late ? wrap(0, 0, 290, lateText, F13, HOT, false, &lateW) : 0; if (late) total += lateH + 14; int last = -1;
  scrollMax = total - (bot - TOP); if (scrollMax < 0) scrollMax = 0; if (stick || scroll > scrollMax) scroll = scrollMax; int y = TOP + 6 - scroll; if (total < bot - TOP) y = bot - total;
  for (int i = 0; i < me.nMessages; i++) { Message& m = me.messages[i]; if (m.number != who) continue; char q[24]; if (gap(i, q, 24)) { mid(0, y + 1, W, S(), q, F13, DIM); y += S() + 7; } int w, h = wrap(0, 0, 214, m.shown(), F16, INK, false, &w); bool mine = m.state != INCOMING; int bw = w + 24 + (mine ? 16 : 0), x = mine ? W - 12 - bw : 12;
    last = i; if (y + h + 18 > TOP && y < bot) { g.round(x, y, bw, h + 16, rad(14), mine ? MINE : CARD2); if (i == held_) { g.rect(mine ? W - 6 : 2, y + 4, 4, h + 8, HOT); } hit(x, y, bw, h + 16, BUBBLE, i); wrap(x + 12, y + 7, 214, m.shown(), F16, m.voice() ? HOT : INK, true); if (m.voice()) hit(x, y, bw, h + 16, PLAY, i); else if (Fix f; placeIn(m.text, f)) { g.disc(x + (mine ? -14 : bw + 14), y + h / 2 + 8, 9, HOT); g.disc(x + (mine ? -14 : bw + 14), y + h / 2 + 8, 3.5f, BG); hit(mine ? x - 28 : x, y, bw + 28, h + 16, SHOWPIN, i); } if (mine) { if (m.state == DELIVERED) tick(x + bw - 20, y + h + 3, INK); else { g.disc(x + bw - 14, y + h + 2, 4.4f, INK); g.disc(x + bw - 14, y + h + 2, 2.6f, MINE); } } } y += h + 24; }
  if (late && last >= 0) { wrap(W - 14 - lateW, y - 2, 290, lateText, F13, look.power ? DIM : HOT, true); if (!look.power) hit(W - 30 - lateW, y - 8, lateW + 30, lateH + 16, OPENAIR); }
  if (total == 8 && c->state == FRIENDS) { mid(0, 90, W, L(), "No messages yet", B16, INK); const char* q = me.clipMode ? "Type a text, or hold the Talk button on the side to record a voice message." : "Type a text, or hold the Talk button on the side and speak."; int w; wrap(0, 0, 250, q, F16, DIM, false, &w); wrap((W - w) / 2, 96 + L(), 250, q, F16, DIM, true); } g.unclip();
  if (c->state != FRIENDS) { g.rect(0, bot, W, H - bot, BG); wrap(24, bot + 40, 272, "You can write once you are friends.", F16, DIM, true); return; }
  if (held_ >= 0) { menuCard(held_); return; }
  if (row) {                                             // the words that fit, the best one in the middle of the thumbs' way: on the left
    offerWords(); int x = 10, n = offer.n; for (int i = 0; i < n; i++) { int w = (300 - 6 * (n - 1)) / n; char s[words::LONGEST + 1]; strcpy(s, offer.w[i]); bool p = isDown(WORD, i); g.round(x, bot + 3, w, 36, rad(10), p ? HOT : CARD2); mid(x + 4, bot + 3, w - 8, 36, s, i ? F16 : B16, p ? ONHOT : i ? DIM : INK); hit(x - 3, bot, w + 6, 42, WORD, i); x += w + 6; }
    bot += 42; }
  if (*edit) field(10, bot + 2, 300, "Message"); else { field(10, bot + 2, 210, "Message"); button(228, bot + 2, 82, "Quick", OPENQUICK, 0, 1); } if (folded) hit(0, bot, *edit ? W : 222, 50, UNFOLD); else keyboard("Send", edit[strspn(edit, " ")]);
}
void Ui::mePage() {
  header("Me", false); char b[48]; area(LISTH); int y = TOP - scroll + (look.size ? 6 : 0); g.text(16, y + 25 - L(), "Your number", F16, DIM); numberText(me.number, b); g.text(16, y + 26, b, B34, INK); { const Font& f = fit(me.name, B22, 190); g.text(16, y + 89 - f.line / 2, me.name, f, INK, 190); } button(218, y + 66, 86, "Edit", EDITME, 0, 1); y += 118; button(16, y, 288, "Settings", OPENSET, 0, 1); y += 56;
  if (me.numberClash) y += wrap(16, y, 288, me.nContacts ? "Another Hail in range uses this number too. Agree on who changes." : "Another Hail in range has this number. Pick another one in Settings.", F16, BAD, true) + 10;
  auto row = [&](const char* k, const char* v, uint16_t c) { int kw = widthOf(k, F16); const Font& f = fit(v, F16, 280 - kw); g.text(16, y + 9, k, F16, DIM); g.text(W - 16 - widthOf(v, f), y + 9 + (L() - f.line) / 2, v, f, c); g.rect(16, y + L() + 16, W - 32, 1, CARD); y += L() + 17; };
  if (int k = me.sharingWith()) { snprintf(b, 48, "Stop sharing location (%d)", k); button(16, y, 288, b, STOPALL, 0, 2); y += 52; }
  if (bySteps) snprintf(b, 48, "Lost, by your steps"); else if (me.fix.ok) snprintf(b, 48, "%d satellites", satellites); else snprintf(b, 48, satellites ? "Searching, %d seen" : "Searching", satellites); row("GPS", b, bySteps ? HOT : me.fix.ok ? GOOD : INK);
  if (me.fix.ok) { snprintf(b, 48, "%.5f, %.5f", me.fix.lat / 1e7, me.fix.lon / 1e7); row("Position", b, INK); } if (me.fix.ok && me.fix.kmh >= 2) { snprintf(b, 48, "%d km/h", me.fix.kmh); row("Speed", b, INK); } if (compass || facing >= 0) { int y0 = y; if (turning >= 0 || compass == 1) snprintf(b, 48, "Set up the compass"); else if (facing < 0) snprintf(b, 48, compass == 3 ? "Metal or a magnet close by" : "Looking..."); else snprintf(b, 48, "%s, %d\xC2\xB0", compass8(facing), (int)(facing + .5f) % 360); row("You face", b, compass == 1 || compass == 3 ? HOT : INK); if (compass) hit(0, y0, W, y - y0, OPENCOMPASS); } { int y0 = y; row("Radio", !radioOk ? "Not answering" : look.power ? "Working" : "Low power, change", !radioOk ? BAD : look.power ? GOOD : HOT); if (radioOk) hit(0, y0, W, y - y0, OPENAIR); } row("Map card", cardOk ? "Found" : "Missing", cardOk ? GOOD : BAD); row("Phone", phone ? "Connected" : "Not connected", phone ? GOOD : INK);
  snprintf(b, 48, "%u sent, %u heard", (unsigned)me.sentPackets, (unsigned)me.gotPackets); row("Packets", b, INK); snprintf(b, 48, "%u", (unsigned)me.passedOn); row("Passed on for others", b, INK); y += 8;
  scrollMax = y + scroll - TOP - LISTH; g.unclip(); tabs();
}
void Ui::settingsPage() {                       // one row for each setting, a tap goes to the next choice
  header("Settings", true); area(H - TOP); int y = TOP - scroll;
  auto row = [&](const char* name, const char* about, const char* value, Act a) {
    int hh = 26 + L() + wrap(0, 0, 288, about, F13, DIM, false); int vw = widthOf(value, B16) + 20; const Font& f = fit(name, B16, 280 - vw); g.text(16, y + 11, name, f, INK, 280 - vw); g.round(W - 16 - vw, y + 7, vw, L() + 8, rad(9), CARD2); g.text(W - 6 - vw, y + 11, value, B16, HOT); wrap(16, y + 13 + L(), 288, about, F13, DIM, true); g.rect(16, y + hh - 1, W - 32, 1, CARD); hit(0, y, W, hh, a); y += hh; };
  y += entry(y, "Look", "Themes, colours, letters", OPENLOOK); y += entry(y, "Easier to use", "Bigger text, stronger colours, bigger keys", OPENEASY); y += entry(y, "Tips", "What it can do, in short", OPENTIPS); y += entry(y, "Signal", "Radio power, how well you hear your friends, and how busy the air is", OPENAIR); y += entry(y, "Time and sun", "Clock, sunrise and sunset, dark at night", OPENSUN);
  row("Talk button", me.clipMode ? "Records, then sends it when you let go" : "They hear you while you speak", me.clipMode ? "Message" : "Live", TALKMODE);
  row("Holding hand", me.rightHand ? "Talk is on the right, Power on the left" : "Talk is on the left, Power on the right", me.rightHand ? "Right" : "Left", HAND);
  row("Speaker", "For talking and voice messages", me.volume == 0 ? "Loud" : me.volume == 1 ? "Middle" : "Quiet", VOLUME);
  y += toggle(y, "Remind me", "Buzzes again after 1 and 3 minutes when you have not seen a text", !look.once, F_AGAIN);
  if (motion) y += toggle(y, "Light when picked up", "Shows the screen for a moment when you lift the Hail. Tap it to go on. Not in standby", !look.noLift, F_LIFT);
  row("Trail on the map", look.noTrail == 1 ? "The way you walked is not kept" : look.noTrail ? "Never sleeps, so it misses nothing. Uses more battery" : "The way you walked, to find back. It pauses while the Hail sleeps", look.noTrail == 1 ? "Off" : look.noTrail ? "Always" : "On", TRAIL);
  y += toggle(y, "Show me nearby", me.visible ? "People in range can find you" : "Only friends know you are here", me.visible, VISIBLE, 0);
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
  if ((int32_t)(hal.ms() - loadingFrom) >= 25) { mapMore = true; return nullptr; }      // reading one from the card takes about 50 ms: show what there is, and the rest in the next pictures
  for (Slot& k : slot) if (!s || k.used < s->used) s = &k;
  if (!s->d && !(s->d = (uint8_t*)malloc(TILE))) return nullptr;
  s->ok = io.readTile(z, x, y, s->d); s->z = z; s->x = x; s->y = y; if (s->ok) { s->used = ++useN; return s->d; } s->used = 0; miss[missN] = {z, x, y}; missN = (missN + 1) % 48; return nullptr;
}
void Ui::mapTiles(int h) {
  mapMore = false; loadingFrom = hal.ms();
  static uint16_t night[256]; const bool red = look.theme == NIGHT; auto dim = [](uint16_t c) { int v = ((c >> 11) * 2 + (c >> 5 & 63) * 2 + (c & 31)) * 23 / 219; return (uint16_t)(v << 11 | (v / 7) << 5); };      // on the red theme the map only has red light too
  const uint16_t land = red ? dim(LAND) : LAND, grid = red ? dim(rgb(0xD8D4C8)) : rgb(0xD8D4C8); double s = 256.0 * (1 << mz);
  if (turned() != 0) {                                    // each dot is fetched from the turned place, so this takes longer
    struct Page_ { const uint8_t* t; uint16_t pal[256]; int up, bx, by; bool ok; }; static Page_* pg = nullptr; static constexpr int NP = 25; if (!pg && !(pg = (Page_*)malloc(NP * sizeof(Page_)))) return;
    double t = turned(), c = cos(t), n = sin(t), X = mx * s, Y = my * s; const int R = 272, x0 = (int)floor((X - R) / 256), y0 = (int)floor((Y - R) / 256); for (int i = 0; i < NP; i++) pg[i].ok = false;
    const int32_t C = (int32_t)lround(c * 65536), S = (int32_t)lround(n * 65536); const int64_t bu = (int64_t)((X - x0 * 256.0) * 65536), bv = (int64_t)((Y - y0 * 256.0) * 65536);
    for (int j = 0; j < h; j++) { uint16_t* d = g.px + j * W; int dy = j - h / 2; int32_t u = (int32_t)(bu - (int64_t)(W / 2) * C - (int64_t)dy * S), v = (int32_t)(bv - (int64_t)(W / 2) * S + (int64_t)dy * C); int was = -1; const Page_* p = nullptr;
      for (int i = 0; i < W; i++, u += C, v += S) { int px = u >> 16, py = v >> 16, a = px >> 8, b = py >> 8, k = b * 5 + a; if (a < 0 || b < 0 || a > 4 || b > 4) { d[i] = land; continue; }
        if (k != was) { was = k; Page_& q = pg[k]; if (!q.ok) { q.ok = true; q.t = nullptr; int tx = x0 + a, ty = y0 + b; for (q.up = 0; q.up < 5 && mz - q.up >= 0; q.up++) if ((q.t = tile(mz - q.up, tx >> q.up, ty >> q.up))) break; q.bx = (tx & ((1 << q.up) - 1)) << 8; q.by = (ty & ((1 << q.up) - 1)) << 8; if (q.t) for (int z = 0; z < 256; z++) { uint16_t e = ((const uint16_t*)q.t)[z]; q.pal[z] = red ? dim(e) : e; } } p = &q; }
        px &= 255; py &= 255; d[i] = p->t ? p->pal[p->t[512 + ((p->by + py) >> p->up) * 256 + ((p->bx + px) >> p->up)]] : px & 63 && py & 63 ? land : grid; } }
    return;
  }
  int ox = (int)floor(mx * s) - W / 2, oy = (int)floor(my * s) - h / 2;
  for (int ty = oy >> 8; ty <= (oy + h - 1) >> 8; ty++) for (int tx = ox >> 8; tx <= (ox + W - 1) >> 8; tx++) {
    int x0 = tx * 256 - ox, y0 = ty * 256 - oy, up = 0; const uint8_t* t = nullptr; for (; up < 5 && mz - up >= 0; up++) if ((t = tile(mz - up, tx >> up, ty >> up))) break;   // no tile at this zoom: enlarge a coarser one
    int bx = (tx & ((1 << up) - 1)) << 8, by = (ty & ((1 << up) - 1)) << 8; const uint16_t* pal = (const uint16_t*)t; if (red && t) { for (int i = 0; i < 256; i++) night[i] = dim(pal[i]); pal = night; }
    for (int j = y0 < 0 ? -y0 : 0; j < 256 && y0 + j < h; j++) { uint16_t* d = g.px + (y0 + j) * W; const uint8_t* r = t ? t + 512 + ((by + j) >> up) * 256 : nullptr; int a = x0 < 0 ? -x0 : 0, e = x0 + 256 > W ? W - x0 : 256; for (int i = a; i < e; i++) d[x0 + i] = r ? pal[r[(bx + i) >> up]] : (i & 63) && (j & 63) ? land : grid; }
  }
}
// Adds the place we are at now to the trail, every 20 m. When there is no room left, every second point goes and the steps get twice as long
void Ui::follows() {
  if (look.noTrail == 1 || !me.fix.ok || (me.fix.lat == lastFix.lat && me.fix.lon == lastFix.lon && lastFix.ok)) return; if (track.n && lastFix.ok && metres(lastFix, me.fix) < track.step) return;
  double kx = mx, ky = my; centre(me.fix); Track::P q = {(uint32_t)(mx * 4294967295.0), (uint32_t)(my * 4294967295.0)}; mx = kx; my = ky; lastFix = me.fix;
  if (track.n == Track::SIZE) { for (int i = 0; i < Track::SIZE / 2; i++) track.p[i] = track.p[i * 2]; track.n = Track::SIZE / 2; if (track.step < 5000) track.step *= 2; } track.p[track.n++] = q; if (!trackDirty) trackAt = hal.ms(); trackDirty = true; if (page == MAP) dirty = true;
}
void Ui::trail(double s, int h) {
  if (track.n < 2) return; const double t = turned(), co = cos(t), si = sin(t), ox = mx * s, oy = my * s, k = s / 4294967295.0; auto put = [&](double a, double b, float& x, float& y) { a -= ox; b -= oy; x = (float)(a * co + b * si + W / 2); y = (float)(b * co - a * si + h / 2); }; uint16_t c = look.theme == NIGHT ? HOT : rgb(0xD0257A); float px = 0, py = 0; bool first = true;
  for (int i = 0; i <= track.n; i++) { float x, y; if (i < track.n) put(track.p[i].x * k, track.p[i].y * k, x, y); else { if (!me.fix.ok || look.noTrail == 1) break; double kx = mx, ky = my; centre(me.fix); put(mx * s, my * s, x, y); mx = kx; my = ky; }
    if (!first && fabsf(x - px) + fabsf(y - py) < 3 && i < track.n - 1) continue; bool far = fabsf(x - px) > 2000 || fabsf(y - py) > 2000; if (!first && !far && !((x < 0 && px < 0) || (x > W && px > W) || (y < 0 && py < 0) || (y > h && py > h))) g.line(px, py, x, y, 3.2f, c); if (first && x > -20 && x < W + 20 && y > -20 && y < h + 20) { g.disc(x, y, 7, rgb(0xFFFFFF)); g.disc(x, y, 5, c); } px = x; py = y; first = false; }
}
bool Ui::placeIn(const char* s, Fix& f) {      // the first place in a text, written like 43.62050, -79.51320
  for (const char* p = s; *p; p++) { if (p > s && ((p[-1] >= '0' && p[-1] <= '9') || p[-1] == '.' || p[-1] == '-')) continue; double v[2]; const char* q = p; int k = 0;
    for (; k < 2; k++) { bool neg = *q == '-'; if (neg) q++; int d = 0; double x = 0; while (*q >= '0' && *q <= '9' && d < 4) { x = x * 10 + *q++ - '0'; d++; } if (!d || d > 3 || *q != '.') break; q++; double u = .1; int m = 0; while (*q >= '0' && *q <= '9') { x += (*q++ - '0') * u; u /= 10; m++; } if (m < 3) break; v[k] = neg ? -x : x; if (!k) { if (*q != ',') break; q++; while (*q == ' ') q++; } }
    if (k == 2 && fabs(v[0]) <= 85 && fabs(v[1]) <= 180) { f = Fix(); f.ok = true; f.lat = (int32_t)(v[0] * 1e7 + (v[0] < 0 ? -.5 : .5)); f.lon = (int32_t)(v[1] * 1e7 + (v[1] < 0 ? -.5 : .5)); return true; } }
  return false;
}
void Ui::pinPage() {                            // who gets the pin
  header("Send it to", true); area(H - TOP); int y = TOP + 8 - scroll; bool any = false; int all = 0; for (int i = 0; i < me.nContacts; i++) all += me.contacts[i].state == FRIENDS;
  if (all > 1) { g.disc(38, y + 32, 20, HOT); icon(6, 38, y + 32, ONHOT, HOT); char b[32]; snprintf(b, 32, "All %d friends", all); g.text(76, y + 32 - L() / 2, b, B16, INK, 200); chevron(W - 26, y + 32, false, DIM); g.rect(76, y + 63, W - 76, 1, CARD); hit(0, y, W, 64, PINTO, 0); y += 64; }
  for (int i = 0; i < me.nContacts; i++) { const Contact& c = me.contacts[i]; if (c.state != FRIENDS) continue; any = true; face(38, y + 32, 20, c); g.text(76, y + 32 - L() / 2, titled(c).s, B16, INK, 200); chevron(W - 26, y + 32, false, DIM); g.rect(76, y + 63, W - 76, 1, CARD); hit(0, y, W, 64, PINTO, c.number); y += 64; }
  if (!any) empty("No friends yet", "Add a friend first, then you can send places.", 150); scrollMax = y + scroll - H; g.unclip();
}
void Ui::map() {
  int h = H - BAR, ch = 24 + L() + S() + 4; if (follow && me.fix.ok) centre(me.fix); else if (!placed && !me.fix.ok) for (int i = 0; i < me.nContacts; i++) if (me.contacts[i].pos.ok) { centre(me.contacts[i].pos); break; } placed = true;
  const double kx = mx, ky = my, s = 256.0 * (1 << mz), tu = turned(), co = cos(tu), si = sin(tu); g.clip(0, 0, W, h); mapTiles(h); trail(s, h); scrollMax = 0; if (!track.pin) pinOpen = false; if (pinOpen) pick = 0; const bool card = pick || pinOpen;
  auto at = [&](const Fix& f, float& x, float& y) { centre(f); double a = (mx - kx) * s, b = (my - ky) * s; x = (float)(a * co + b * si + W / 2); y = (float)(b * co - a * si + h / 2); mx = kx; my = ky; }; if (facing >= 0) facingShown = facing;
  Fix pf; pf.ok = track.pin; pf.lat = track.pinLat; pf.lon = track.pinLon; float x, y; int live = 0; if (me.fix.ok) { at(me.fix, x, y); if (facing >= 0) { float a = facing - (float)(tu * 57.29578), r = a * .0174532925f; g.arrow(x + 19 * sinf(r), y - 19 * cosf(r), 13, a, rgb(0xFFFFFF), .9f); g.arrow(x + 19 * sinf(r), y - 19 * cosf(r), 9.5f, a, BLUE, .85f); } g.disc(x, y, 11, rgb(0xFFFFFF)); g.disc(x, y, 8, BLUE); }
  for (int i = 0; i < me.nDots; i++) { const Node::Dot& d = me.dots[i]; Fix f; f.lat = d.lat; f.lon = d.lon; at(f, x, y); if (x < -9 || y < -9 || x > W + 9 || y > h + 9) continue; g.disc(x, y, 7.5f, rgb(0xFFFFFF)); g.disc(x, y, 6, d.far == 2 || (d.lng == 2 && !d.far) ? rgb(0x1E9E50) : d.lng == 2 ? rgb(0xF08A1C) : rgb(0xD0302A)); }
  for (int i = 0; i < me.nContacts; i++) { Contact& c = me.contacts[i]; if (!c.pos.ok) continue; live += c.live; at(c.pos, x, y); int low = h - (pick ? ch + 34 : 20); bool off = x < 20 || y < 70 || x > W - 20 || y > low; if (off) { x = x < 20 ? 20 : x > W - 20 ? W - 20 : x; y = y < 70 ? 70 : y > low ? low : y; }
    bool p = pick == c.number; g.disc(x, y, p ? 20 : 17, p ? HOT : BG); face(x, y, off ? 11 : 15, c); if (!c.live) g.line(x - 11, y + 11, x + 11, y - 11, 2.5f, BG); hit((int)x - 22, (int)y - 22, 44, 44, PICK, c.number); }
  if (track.pin) { at(pf, x, y); if (x > -20 && x < W + 20 && y > -10 && y < h + 40) { for (int k = 0; k < 14; k++) g.line(x - 9 + k * .64f, y - 16 + k * 1.15f, x + 9 - k * .64f, y - 16 + k * 1.15f, 1.7f, rgb(0xFFFFFF)); g.disc(x, y - 21, 13, rgb(0xFFFFFF)); g.disc(x, y - 21, 10.5f, HOT); g.disc(x, y - 21, 4, rgb(0xFFFFFF)); hit((int)x - 22, (int)y - 42, 44, 48, PINCARD); } }
  auto ctl = [&](int cy, Act a) { g.round(W - 64, cy, 56, 54, rad(14), BG); hit(W - 68, cy - 2, 68, 58, a); return cy + 27; }; float cx = W - 36; int base = card ? h - ch - 246 : h - 238; int c1 = ctl(base, ZIN), c2 = ctl(base + 58, ZOUT), c3 = ctl(base + 116, LOCATE), c4 = ctl(base + 174, FIT);      // big enough for gloves
  g.line(cx - 10, c1, cx + 10, c1, 3, INK); g.line(cx, c1 - 10, cx, c1 + 10, 3, INK); g.line(cx - 10, c2, cx + 10, c2, 3, INK); if (follow && look.turnMap && facing >= 0) { g.arrow(cx, c3 - 1, 12, -facing, BLUE); } else { g.disc(cx, c3, 9, follow ? BLUE : INK); g.disc(cx, c3, 6.4f, BG); g.disc(cx, c3, 3.4f, follow ? BLUE : INK); } g.disc(cx - 7, c4 - 6, 4, INK); g.disc(cx + 7, c4 - 2, 4, INK); g.disc(cx - 1, c4 + 8, 4, INK);
  char b[64]; if (bySteps) snprintf(b, 64, "No GPS, by your steps"); else if (!me.fix.ok) snprintf(b, 64, "Searching for GPS"); else if (live) snprintf(b, 64, live == 1 ? "1 friend live" : "%d friends live", live); else snprintf(b, 64, "No friend is sharing"); if (me.fix.ok && !bySteps && me.fix.kmh >= 2) { size_t z = strlen(b); if (!live) z = 0; snprintf(b + z, 64 - z, "%s%d km/h", z ? ", " : "", me.fix.kmh); } int bw = widthOf(b, B16) + 28, bh = L() + 13; g.round(10, 10, bw, bh, rad(17), BG); g.text(24, 17, b, B16, INK); if (live) hit(10, 10, bw, bh, FIT); int ny = 16 + bh; g.round(W / 2 - 18, 3, 36, 4, 2, rgb(0x55524A));
  if (int k = me.sharingWith()) { snprintf(b, 64, "You share with %d", k); int w2 = widthOf(b, F13) + 24; g.round(10, 16 + bh, w2, S() + 9, rad(13), HOT); g.text(22, 21 + bh, b, F13, ONHOT); hit(6, 12 + bh, w2 + 8, S() + 17, MYSHARE); ny += S() + 15; }
  if (mapNote) { int w2 = widthOf(mapNote, F13) + 24; g.round(10, ny, w2, S() + 9, rad(13), BG); g.text(22, ny + 5, mapNote, F13, INK); }
  if (Contact* c = pick ? me.find(pick) : nullptr) { int y0 = h - ch - 10; g.round(10, y0, W - 20, ch, rad(16), BG); face(44, y0 + ch / 2, 20, *c); g.text(76, y0 + 12, titled(*c).s, B16, INK, 130); char q[24], a[24]; away(*c, q, 24); ago(hal.ms() - c->posAt, a, 24); snprintf(b, 64, "%s, %s", q, a); g.text(76, y0 + 15 + L(), b, fit(b, F13, 148), c->live ? GOOD : DIM, 148); hit(10, y0, W - 100, ch, OPENCONTACT, pick); button(W - 92, y0 + ch / 2 - 22, 72, "Chat", OPENCHAT, pick); } else pick = 0;
  if (pinOpen) { int y0 = h - ch - 10; Contact t; t.pos = pf; g.round(10, y0, W - 20, ch, rad(16), BG); g.text(24, y0 + 12, "Pin", B16, INK, 120); char q[32]; away(t, q, 32); g.text(24, y0 + 15 + L(), q, fit(q, F13, 126), DIM, 126); hit(10, y0, 140, ch, NOTHING); button(156, y0 + ch / 2 - 22, 72, "Clear", DROPPIN, 0, 1); button(W - 86, y0 + ch / 2 - 22, 70, "Send", SENDPIN); }
  g.text(6, h - (card ? ch + 26 : 16), "\xC2\xA9 OpenStreetMap", FAMILIES[look.family].r[0], look.theme == NIGHT ? DIM : rgb(0x55524A)); g.unclip(); tabs();
}

// ------------------------------------------------------------------ the look
void Ui::applyLook() {
  const Theme& t = THEMES[look.theme]; BG = rgb(t.bg); CARD = rgb(t.card); CARD2 = rgb(t.card2); INK = rgb(t.ink); DIM = rgb(t.dim); HOT = rgb(accentOf(look)); ONHOT = rgb(onAccent(look)); GOOD = rgb(t.good); BAD = rgb(t.bad); MINE = rgb(t.mine);
  const Family& f = FAMILIES[look.family]; const Font* r = look.bold ? f.b : f.r; int k = look.size; F13 = {r + k}; F16 = {r + 1 + k}; B16 = {f.b + 1 + k}; B22 = {f.b + (k == 2 ? 4 : 3)}; B34 = {f.b + 5}; BAR = 58 + k * 5; LISTH = H - TOP - BAR; dirty = sheetStale = true;
}
void Ui::begin() { Look l; if (io.lookKept(&l, sizeof l) == sizeof l && l.sane()) { look = l; if (look.zone >= sun::NZONES) look.zone = 0; } Track* t = new Track; if (io.trackKept(t, sizeof *t) == sizeof *t && t->magic == Track::MAGIC && t->n <= Track::SIZE && t->step >= 20 && abs(t->pinLat) <= 850000000 && abs(t->pinLon) <= 1800000000) track = *t; delete t; applyLook(); }
void Ui::keepNow() { if (trackDirty) { trackDirty = false; io.keepTrack(&track, sizeof track); } if (lookDirty) { lookDirty = false; io.keepLook(&look, sizeof look); } }
void Ui::set(Field f, int v) {
  auto theme = [&](int t) { if (THEMES[t].dark != THEMES[look.theme].dark) look.other = look.theme; look.theme = t; };
  switch (f) {
    case F_THEME: theme(v % NTHEMES); break; case F_ACCENT: look.accent = v % NACCENTS; break; case F_FAMILY: look.family = v & 3; break; case F_SIZE: look.size = v % 3; break; case F_BOLD: look.bold = v; break; case F_SHAPE: look.shape = v % 3; break;
    case F_CALM: look.calm = v; break; case F_BIGKEYS: look.bigKeys = v; break; case F_KEYBUZZ: look.keyBuzz = v; if (v) io.click(); break; case F_STAY: look.stay = v & 3; break; case F_WORDS: look.noWords = !v; break;
    case F_ZONE: look.zone = v % sun::NZONES; break; case F_SUMMER: look.summer = v % 3; break; case F_HOURS: look.hours24 = v; break; case F_DUSK: look.dusk = v; look.night = 0; duskAt = 0; break; case F_AGAIN: look.once = !v; break; case F_LIFT: look.noLift = !v; break; case F_POWER: look.power = v % 3; break;
    case F_STRONG: { bool dark = THEMES[look.theme].dark; if (v) { look.before = look.theme; look.theme = dark ? STRONGDARK : STRONGLIGHT; } else look.theme = look.before < STRONGDARK && THEMES[look.before].dark == dark ? look.before : dark ? 0 : 4; break; }
  }
  applyLook(); lookDirty = true; lookAt = hal.ms();
}
const Font& Ui::fit(const char* s, const Font& f, int w) const {
  const Font* p = &f; if (widthOf(s, *p) <= w) return *p; const Family& m = FAMILIES[look.family]; const Font* first = p >= m.b && p < m.b + 6 ? m.b : m.r; if (p < first || p >= first + 6) return *p; while (p > first && widthOf(s, *p) > w) p--; return *p;
}
int Ui::section(int y, const char* s) { g.text(16, y + 14, s, FAMILIES[look.family].b[look.size], HOT, 288); return S() + 22; }
int Ui::entry(int y, const char* name, const char* about, Act a) {
  int hh = 26 + L() + wrap(0, 0, 260, about, F13, DIM, false);   g.text(16, y + 11, name, fit(name, B16, 260), INK, 260); wrap(16, y + 13 + L(), 260, about, F13, DIM, true); chevron(W - 26, y + hh / 2, false, DIM); g.rect(16, y + hh - 1, W - 32, 1, CARD); hit(0, y, W, hh, a); return hh;
}
int Ui::toggle(int y, const char* name, const char* about, bool on, Act a, int32_t arg) {
  int hh = 26 + L() + wrap(0, 0, 220, about, F13, DIM, false); g.text(16, y + 11, name, fit(name, B16, 220), INK, 220); wrap(16, y + 13 + L(), 220, about, F13, DIM, true); int x = W - 70, k = y + hh / 2 - 15;
  g.round(x, k, 54, 30, rad(12) > 15 ? 15 : rad(15), on ? HOT : CARD2); if (look.shape == 2) g.round(x + (on ? 28 : 4), k + 4, 22, 22, 2, on ? ONHOT : DIM); else g.disc(x + (on ? 39 : 15), k + 15, 11, on ? ONHOT : DIM);
  g.rect(16, y + hh - 1, W - 32, 1, CARD); hit(0, y, W, hh, a, arg); return hh;
}
void Ui::segments(int y, const char* const* names, int n, int on, Field f, bool letters) {      // one of a few, side by side
  int w = 288 / n; g.round(16, y, w * n, 44, rad(12), CARD2); for (int i = 0; i < n; i++) { if (i == on) g.round(16 + i * w + 2, y + 2, w - 4, 40, rad(10), HOT); mid(16 + i * w + 4, y, w - 8, 44, names[i], letters ? FAMILIES[look.family].b[1 + i] : (const Font&)B16, i == on ? ONHOT : INK); hit(16 + i * w, y, w, 44, SET, f << 8 | i); }
}
void Ui::lookPage() {
  header("Look", true); area(H - TOP); int y = TOP - scroll; y += section(y, "Theme"); const Font& tiny = FAMILIES[look.family].r[0];
  for (int i = 0; i < NTHEMES; i++) { const Theme& t = THEMES[i]; int x = 13 + i % 4 * 75, yy = y + i / 4 * 82; if (look.theme == i) g.round(x - 3, yy - 3, 75, 58, 13, HOT); else g.round(x - 1, yy - 1, 71, 54, 11, DIM); g.round(x, yy, 69, 52, 10, rgb(t.bg));
    g.round(x + 7, yy + 8, 34, 11, 5, rgb(t.card2)); g.round(x + 26, yy + 23, 36, 11, 5, rgb(t.mine)); g.disc(x + 13, yy + 41, 5, rgb(t.hot)); g.rect(x + 24, yy + 40, 32, 3, rgb(t.ink)); mid(x - 3, yy + 57, 75, 17, t.name, tiny, look.theme == i ? INK : DIM); hit(x - 3, yy - 3, 75, 82, SET, F_THEME << 8 | i); }
  y += 164; char b[48]; snprintf(b, 48, "Colour: %s", look.theme == NIGHT ? "always red here" : ACCENTS[look.accent].name); y += section(y, b);
  for (int i = 0; i < NACCENTS; i++) { Look k = look; k.accent = i; int x = 40 + i % 5 * 60, yy = y + 20 + i / 5 * 48; if (look.accent == i) { g.disc(x, yy, 21, INK); g.disc(x, yy, 18.5f, BG); } g.disc(x, yy, 16, rgb(accentOf(k))); if (!i) g.disc(x, yy, 5, rgb(onAccent(k))); hit(x - 30, yy - 24, 60, 48, SET, F_ACCENT << 8 | i); }
  y += 94; y += section(y, "Letters");
  for (int i = 0; i < 4; i++) { const Font& f = FAMILIES[i].b[1 + look.size]; if (look.family == i) g.round(10, y, W - 20, 44, rad(12), CARD2); g.text(24, y + (44 - f.line) / 2 + 1, FAMILIES[i].name, f, INK, 180); const Font& q = FAMILIES[i].r[1 + look.size]; int w = widthOf("Aa 123", q); g.text(W - 24 - w, y + (44 - q.line) / 2 + 1, "Aa 123", q, look.family == i ? HOT : DIM); hit(0, y, W, 46, SET, F_FAMILY << 8 | i); y += 46; }
  static const char *Z[] = {"Normal", "Large", "Largest"}, *P[] = {"Soft", "Round", "Square"}; y += section(y, "Text size"); segments(y, Z, 3, look.size, F_SIZE, true); y += 48; y += section(y, "Corners"); segments(y, P, 3, look.shape, F_SHAPE); y += 52;
  y += toggle(y, "Bold text", "All letters thicker", look.bold, F_BOLD); scrollMax = y + scroll - H + 8; g.unclip();
}
void Ui::easyPage() {
  header("Easier to use", true); area(H - TOP); int y = TOP - scroll; static const char *Z[] = {"Normal", "Large", "Largest"}, *T[] = {"30 s", "1 min", "3 min", "10 min"};
  y += section(y, "Text size"); segments(y, Z, 3, look.size, F_SIZE, true); y += 52;
  y += toggle(y, "Bold text", "All letters thicker", look.bold, F_BOLD); y += toggle(y, "Strong contrast", "Black, white and one clear colour", look.theme >= STRONGDARK, F_STRONG);
  y += toggle(y, "Big keys", "Half as wide again, in the order of the alphabet", look.bigKeys, F_BIGKEYS); y += toggle(y, "Suggest words", "Tap a word over the keyboard to finish it", !look.noWords, F_WORDS); y += toggle(y, "Buzz when I press", "So you feel that it counted", look.keyBuzz, F_KEYBUZZ); y += toggle(y, "Less movement", "Menus appear at once, lists stop where you let go", look.calm, F_CALM);
  y += section(y, "Screen stays on"); segments(y, T, 4, look.stay, F_STAY); y += 58; scrollMax = y + scroll - H + 8; g.unclip();
}
// ------------------------------------------------------------------ the clock and the sun
bool Ui::clockText(uint32_t utc, char* o) const {       // room for 9
  if (!utc) return false; sun::Local l = sun::split((int64_t)utc + sun::shift(utc, look.zone, look.summer) * 60); if (look.hours24) snprintf(o, 9, "%d:%02d", l.hour % 24, l.minute % 60); else snprintf(o, 9, "%d:%02d %s", (l.hour + 11) % 12 + 1, l.minute % 60, l.hour < 12 ? "am" : "pm"); return true;
}
bool Ui::sunToday(sun::Day& d) const {                  // here, or where we were last
  uint32_t t = hal.epoch(); if (!t) return false; double la, lo; if (me.fix.ok) { la = me.fix.lat / 1e7; lo = me.fix.lon / 1e7; } else if (track.n) { const Track::P& p = track.p[track.n - 1]; lo = p.x * (360 / 4294967296.0) - 180; la = atan(sinh(3.141592653589793 * (1 - p.y / 2147483648.0))) * 57.29577951308232; } else if (track.pin) { la = track.pinLat / 1e7; lo = track.pinLon / 1e7; } else return false;
  int s = sun::shift(t, look.zone, look.summer) * 60; d = sun::day(la, lo, ((int64_t)t + s) / 86400 * 86400 - s); return true;
}
void Ui::remind() {                                     // a text you did not notice
  if (!remindAt) return; if (look.once || !waiting()) { remindAt = 0; return; }
  if ((int32_t)(hal.ms() - remindAt) >= (reminded ? 170000 : 60000)) { if (!look.quiet) io.buzz(); if (reminded++) remindAt = 0; }
}
void Ui::daylight(uint32_t now) {                       // dark after sunset, light after sunrise. In between you may choose something else
  if (!look.dusk || (duskAt && now - duskAt < 20000)) return; duskAt = now | 1; sun::Day d; if (!sunToday(d)) return; int64_t t = hal.epoch(); uint8_t is = (d.always ? d.always < 0 : t < d.rise || t >= d.set) ? 2 : 1; if (is == look.night) return;
  look.night = is; lookDirty = true; lookAt = now; if (THEMES[look.theme].dark != (is == 2)) { uint8_t was = look.theme; look.theme = THEMES[look.other].dark == (is == 2) ? look.other : is == 2 ? 0 : 4; look.other = was; applyLook(); }
}
void Ui::sunPage() {
  header("Time and sun", true); area(H - TOP); int y = TOP - scroll; char b[64], q[12], r[12]; uint32_t t = hal.epoch(); static const char *D[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"}, *M[] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
  if (!clockText(t, q)) y += wrap(16, y + 12, 288, "The time comes from GPS, or from a connected phone. Nothing yet.", F16, DIM, true) + 24;
  else { g.text(16, y + 4, q, B34, INK); sun::Local l = sun::split((int64_t)t + sun::shift(t, look.zone, look.summer) * 60); snprintf(b, 64, "%s, %s %d", D[l.week % 7], M[(l.m + 11) % 12], l.d); y += 8 + B34.p->line; g.text(16, y, b, fit(b, F16, 288), DIM, 288); y += L() + 12;
    sun::Day d; if (!sunToday(d)) y += wrap(16, y, 288, "Sunrise and sunset need a GPS position.", F16, DIM, true) + 14;
    else if (d.always) y += wrap(16, y, 288, d.always > 0 ? "The sun does not go down today." : "The sun does not come up today.", F16, HOT, true) + 14;
    else {                                              // the way of the sun over the horizon, from two hours before sunrise to two hours after sunset
      int64_t from = d.rise - 7200, span = d.set - d.rise + 14400; int hy = y + 70; double w = 6.283185307179586 / 86400, c0 = cos((d.rise - d.noon) * w), k = 62 / (1 - c0); if (k > 90) k = 90; float px = 0, py = 0; auto high = [&](int64_t at) { return (float)(hy - (cos((at - d.noon) * w) - c0) * k); };
      g.clip(0, y > TOP ? y : TOP, W, y + 96 > H ? H - (y > TOP ? y : TOP) : y + 96 - (y > TOP ? y : TOP)); g.rect(16, hy, 288, 1, DIM); for (int i = 0; i <= 48; i++) { float x = 16 + i * 6, v = high(from + span * i / 48); if (i) g.line(px, py, x, v, v > hy + 1 || py > hy + 1 ? 2.f : 3.4f, v > hy + 1 || py > hy + 1 ? CARD2 : HOT); px = x; py = v; }
      bool up = (int64_t)t >= d.rise && (int64_t)t < d.set; if ((int64_t)t > from && (int64_t)t < from + span) { float x = 16 + 288.f * ((int64_t)t - from) / span, v = high(t); g.disc(x, v, 11, BG); g.disc(x, v, 8, up ? HOT : DIM); } g.clip(0, TOP, W, H - TOP); y += 100;
      clockText((uint32_t)d.rise, q); clockText((uint32_t)d.set, r); g.text(16, y, "Sunrise", F13, DIM); g.text(16, y + S(), q, fit(q, B22, 140), INK); { const Font& f = fit(r, B22, 140); g.text(304 - widthOf("Sunset", F13), y, "Sunset", F13, DIM); g.text(304 - widthOf(r, f), y + S(), r, f, INK); } y += S() + B22.p->line + 10;
      int m = (int)(((up ? d.set : (int64_t)t < d.rise ? d.rise : 0) - (int64_t)t) / 60); if (up) snprintf(b, 64, "%d h %02d min until sunset", m / 60, m % 60); else if ((int64_t)t < d.rise) snprintf(b, 64, "%d h %02d min until sunrise", m / 60, m % 60); else snprintf(b, 64, "The sun is down"); g.text(16, y, b, fit(b, B16, 288), up ? GOOD : DIM); y += L() + 8;
      clockText((uint32_t)d.rise - 1800, q); clockText((uint32_t)d.set + 1800, r); snprintf(b, 64, "Half an hour before and after: %s and %s", q, r); y += wrap(16, y, 288, b, F13, DIM, true) + 10; }
    sun::Moon m = sun::moon(t); const int cx = 32, cy = y + 16, R = 15; const bool dark = THEMES[look.theme].dark; if (!dark) g.disc(cx, cy, R + 1.5f, DIM); g.disc(cx, cy, R, dark ? CARD2 : DIM);
    for (int i = -R; i < R; i++) { float w = sqrtf(R * R - (i + .5f) * (i + .5f)), a = w * (1 - 2 * (float)m.lit), x0 = m.growing ? a : -w, x1 = m.growing ? w : -a; int p = (int)lroundf(cx + x0), q = (int)lroundf(cx + x1); if (q > p) g.rect(p, cy + i, q - p, 1, dark ? INK : BG); }
    int pc = (int)(m.lit * 100 + .5); snprintf(b, 64, pc < 2 ? "New moon" : pc > 98 ? "Full moon" : "Moon %d%% lit, %s", pc, m.growing ? "growing" : "shrinking"); g.text(60, y + 16 - L() / 2, b, fit(b, F16, 244), INK, 244); y += 44; }
  g.rect(16, y, W - 32, 1, CARD); y += toggle(y, "Dark after sunset", "Changes the theme by itself, and back at sunrise", look.dusk, F_DUSK); y += toggle(y, "24 hours", "17:30 instead of 5:30 pm", look.hours24, F_HOURS);
  y += section(y, "Time zone"); g.round(16, y, 288, 44, rad(12), CARD2); chevron(32, y + 22, true, INK); chevron(284, y + 22, false, INK); mid(52, y, 216, 44, sun::ZONES[look.zone].name, B16, INK); hit(0, y, W / 2, 46, SET, F_ZONE << 8 | (look.zone + sun::NZONES - 1) % sun::NZONES); hit(W / 2, y, W / 2, 46, SET, F_ZONE << 8 | (look.zone + 1) % sun::NZONES); y += 48;
  static const char* P[] = {"By itself", "Always", "Never"}; y += section(y, "Summer time"); segments(y, P, 3, look.summer, F_SUMMER); y += 58; scrollMax = y + scroll - H; g.unclip();
}
void Ui::trialPage() {                          // how far it reaches: small packets back and forth
  Contact* c = me.find(who); if (!c) { open(FRIENDSP); friends(); return; } header("Range test", true); area(H - TOP - 68); int y = TOP + 6 - scroll; const Node::Trial& r = me.trial; bool on = r.who == who && !r.find; char b[64], q[24]; int n = r.sent[0] + r.sent[1] - r.wait;
  if (!on && !r.sent[0]) y += wrap(16, y, 288, "Sends a small packet to your friend every ten seconds, for up to an hour, and shows which ones are answered. Walk away and see how far it goes. Both Hails stay awake meanwhile.", F16, DIM, true) + 14;
  else {
    const char* s = !n ? "Calling..." : r.last ? "They answer" : r.row > 3 ? "Out of reach" : "No answer"; uint16_t k = !n ? DIM : r.last ? GOOD : r.row > 3 ? BAD : HOT; g.text(16, y, s, fit(s, B34, 288), k, 288); y += B34.p->line + 2;
    q[0] = 0; if (c->pos.ok && me.fix.ok) away(*c, q, 24); if (r.rssi) snprintf(b, 64, "%s%s%d dBm", q, *q ? ", " : "", r.rssi); else snprintf(b, 64, "%s", q); g.text(16, y, b, fit(b, F16, 288), INK, 288); y += L() + 14;
    static const char* N[] = {"Quick texts", "Furthest reach"}; for (int i = 0; i < 2; i++) { int all = r.sent[i] - (r.wait && r.longer == i), pc = all ? r.got[i] * 100 / all : 0; snprintf(b, 64, "%d of %d", r.got[i], all); g.text(16, y, N[i], F16, DIM); g.text(304 - widthOf(b, B16), y, b, B16, INK); y += L() + 5; g.round(16, y, 288, 12, rad(6) > 6 ? 6 : rad(6), CARD2); if (pc) g.round(16, y, 12 + 276 * pc / 100, 12, rad(6) > 6 ? 6 : rad(6), pc > 80 ? GOOD : pc > 40 ? HOT : BAD); y += 24; }
    y += 2; if (me.nDots) { button(16, y, 288, "Show on the map", TRIALMAP, 0, 1); y += 52; } y += wrap(16, y, 288, me.nDots ? "Green dots: everything arrived. Orange: only the furthest reach. Red: nothing." : "With GPS, the map shows where it worked.", F13, DIM, true) + 8;
    if (!c->pos.ok) y += wrap(16, y, 288, "Ask your friend to share where they are, then you see the distance here.", F13, DIM, true) + 8; }
  scrollMax = y + scroll - (H - 68); g.unclip(); button(16, H - 60, 288, on ? "Stop" : r.sent[0] ? "Start again" : "Start", TRIALGO, 0, on ? 2 : 0);
}
// A ring with north on it, and a pointer
void Ui::ring(float x, float y, float r, float way, bool known, uint16_t c, bool letters) {
  g.disc(x, y, r, CARD2); g.disc(x, y, r - 9, BG); if (facing >= 0) for (int i = 0; i < 12; i++) { float a = (i * 30 - facing) * .0174532925f, s = sinf(a), k = -cosf(a); if (i % 3 || (i && !letters)) { g.disc(x + (r - 4.5f) * s, y + (r - 4.5f) * k, 1.8f, DIM); continue; } if (!letters) g.disc(x + (r - 4.5f) * s, y + (r - 4.5f) * k, L() * .55f, BG); static const char* N[] = {"N", "E", "S", "W"}; const char* t = N[i / 3]; const float q = letters ? r - 24 : r - 4.5f; g.text((int)(x + q * s - widthOf(t, B16) / 2.f + .5f), (int)(y + q * k - L() / 2.f + .5f), t, B16, i ? DIM : HOT); }
  if (known) { float a = way * .0174532925f; g.arrow(x + (r - 3) * sinf(a), y - (r - 3) * cosf(a), 25, way, BG, .8f); g.arrow(x + (r - 3) * sinf(a), y - (r - 3) * cosf(a), 20, way, c, .76f); }
}
void Ui::compassPage() {
  header("Compass", true); int y = TOP + 8; char b[24]; const int r = look.size == 2 ? turning >= 0 ? 66 : 78 : look.size ? 82 : 92; if (facing >= 0) facingShown = facing;
  if (turning >= 0) {
    g.disc(160, y + r + 8, r, CARD2); int n = turning * 48 / 100; for (int i = 0; i < 48; i++) { float a = i * 7.5f * .0174532925f; g.disc(160 + (r - 5) * sinf(a), y + r + 8 - (r - 5) * cosf(a), 4.5f, i < n ? GOOD : CARD); } g.disc(160, y + r + 8, r - 12, BG); snprintf(b, 24, "%d%%", turning); mid(70, y + r + 8 - B34.p->line / 2, 180, B34.p->line, b, B34, INK);
    y += 2 * r + 26; y += wrap(16, y, 288, "Turn the Hail slowly in all directions, also upside down and on its sides, like rolling a ball in your hands.", F16, INK, true) + 8; wrap(16, y, 288, "Not beside metal or a car.", F13, DIM, true); button(16, H - 60, 288, "Stop", TURNIT, 0, 1); return;
  }
  ring(160, y + r + 8, r, 0, facing >= 0, HOT); if (facing >= 0) { snprintf(b, 24, "%d\xC2\xB0", (int)(facing + .5f) % 360); mid(90, y + r + 4 - B34.p->line / 2, 140, B34.p->line, b, B34, INK); mid(90, y + r + 4 + B34.p->line / 2, 140, L(), compass8(facing), B16, DIM); }
  y += 2 * r + 30; const char* s = compass == 1 ? "First it has to learn the magnets inside the Hail itself. That takes about 20 seconds." : compass == 3 ? "Something magnetic is close: a car, metal or a magnet. Move a few steps away. If it stays, set it up again." : facing < 0 ? "Hold the Hail still for a moment." : "The way you look, from true north. Hold the Hail flat or upright. Set it up again after a battery change, or when it is off."; wrap(16, y, 288, s, F16, compass == 3 ? HOT : DIM, true);
  button(16, H - 60, 288, compass == 1 ? "Set it up" : "Set it up again", TURNIT, 0, compass != 1);
}
void Ui::findPage() {                           // to a friend, by GPS and by the strength of the radio
  Contact* c = me.find(who); if (!c || c->state != FRIENDS) { open(FRIENDSP); friends(); return; } char b[64]; snprintf(b, 64, "Find %s", titled(*c).s); header(b, true); uint32_t now = hal.ms(); if (facing >= 0) facingShown = facing; const Finder& f = finder; const Node::Trial& t = me.trial; const int r = look.size == 2 ? 74 : look.size ? 82 : 92;
  float way = 0; Finder::By by = f.way(now, way); const bool any = f.answered(now) || f.placed(now), g1 = f.placed(now), known = by && facing >= 0; uint16_t k = f.near > .66f ? GOOD : f.near > .33f ? HOT : BAD; int y = TOP + 20 + r; ring(160, y, r, way - facing, known, k, false);
  if (g1 && f.metres > 15) { if (f.metres < 1000) snprintf(b, 64, "%d m", (int)(f.metres / 5 + .5f) * 5); else snprintf(b, 64, "%.1f km", f.metres / 1000); } else if (g1) snprintf(b, 64, "Close"); else if (any) snprintf(b, 64, "%d%%", (int)(f.near * 100 + .5f)); else snprintf(b, 64, "..."); mid(90, y - B34.p->line / 2 - 8, 140, B34.p->line, b, B34, INK);
  const char* d = !any ? "" : f.trend > 0 ? "Getting closer" : f.trend < 0 ? "Further away" : g1 ? f.metres > 15 ? compass8(f.bearing) : "within GPS error" : "signal"; mid(86, y + B34.p->line / 2 - 8, 148, S(), d, F13, f.trend > 0 ? GOOD : f.trend < 0 ? BAD : DIM);
  y += r + 14; g.round(16, y, 288, 14, 7, CARD2); if (any) g.round(16, y, 14 + (int)(274 * f.near), 14, 7, k); y += 22;
  const bool asleep = c->asleep && !t.n; char q[96]; const char* s = q; if (!t.who) s = "Stopped after half an hour."; else if (!any) s = asleep ? "Their Hail sleeps. Waking it, up to a minute..." : t.row > 4 ? "No answer. Go higher or closer, it keeps trying." : "Calling their Hail...";
  else if (!f.answered(now)) s = "The radio does not hear them now. The arrow goes by their last position."; else if (by == Finder::GPS) snprintf(q, 96, "%s", facing >= 0 ? "Follow the arrow. Close by, the radio takes over." : compass == 1 ? "Set up the compass to get an arrow." : "Walk a few steps to get an arrow."); else if (by == Finder::RADIO) s = facing >= 0 ? "The arrow shows where the signal is strongest." : "Walk to where it beeps faster."; else s = facing >= 0 ? "Hold it at your chest and turn round slowly: then the arrow shows where the signal is strongest." : "Walk slowly. Faster, higher beeps: you get closer.";
  y += wrap(16, y, 288, s, F16, any ? INK : DIM, true) + 6; if (!t.who) button(16, H - 60, 288, "Start again", OPENFIND, who); else { button(16, H - 60, 140, look.noFindSound ? "Sound: off" : "Sound: on", FINDSOUND, 0, 1); button(164, H - 60, 140, look.noFindBuzz ? "Buzz: off" : "Buzz: on", FINDBUZZ, 0, 1);
    if (compass == 1) { if (y < H - 112) button(16, H - 112, 288, "Set up the compass", OPENCOMPASS, 0, 1); } else if (!c->pos.ok && y < H - 112) { bool asked = askedAt && now - askedAt < 60000; if (!asked) button(16, H - 112, 288, "Ask where they are", ASKWHERE, 0, 1); else mid(16, H - 104, 288, L(), "Asked. They can share their location.", F13, GOOD); } }
}
void Ui::seek() {
  uint32_t now = hal.ms(); if (facing >= 0 && (page == MAP || page == FIND || page == COMPASSP || page == ME) && now - seekAt > (page == ME ? 500u : 80u)) { float d = fabsf(facing - facingShown); if (d > 180) d = 360 - d; if (facingShown < 0 || d > (page == MAP && !look.turnMap ? 4 : 2)) { seekAt = now; facingShown = facing; dirty = true; } }
  if (!finding()) return; Contact* c = me.find(who); if (!c) return; if (me.trial.n != findN) { findN = me.trial.n; finder.heard(now, me.trial.rssi, me.trial.softly, facing); dirty = true; }
  if (c->pos.ok && me.fix.ok && now - c->posAt < 45000) { finder.place(now, (float)metres(me.fix, c->pos), (float)bearing(me.fix, c->pos)); finder.placeAt = c->posAt; } static uint32_t at = 0; if (now - at > 400) { at = now; dirty = true; }
  if (finder.tick(now) && finder.beep(now)) io.beep(finder.hz(), finder.ms(), !look.noFindSound, !look.noFindBuzz);
}
void Ui::airPage() {                            // what the radio hears
  header("Signal", true); area(H - TOP); int y = TOP - scroll; static const char* P[] = {"Low", "Middle", "Full"};
  y += section(y, "Radio power"); segments(y, P, 3, look.power, F_POWER); y += 50; y += wrap(16, y, 288, look.power == 2 ? "The furthest reach. Never without the antenna: that can break the radio." : look.power ? "Shorter reach, easier on the battery." : "For trying out on a table. For real use choose Full, with the antenna on.", F13, DIM, true) + 4; y += section(y, "The air around you"); int n = 0, loud = 0, sum = 0; for (int8_t v : noise) if (v) { n++; sum += v; loud += v > -105; }
  const char* how = !n ? "Listening..." : loud > 20 ? "Very busy" : loud > 6 || sum / n > -108 ? "Busy" : "Quiet"; g.text(16, y + 4, how, B22, !n ? DIM : loud > 20 ? BAD : loud > 6 || sum / n > -108 ? HOT : GOOD); y += B22.p->line + 8;
  y += wrap(16, y, 288, !n ? "It takes a minute or two to listen to all channels." : loud > 20 ? "Something strong is sending close by. Move away from electronics, or go higher." : loud > 6 || sum / n > -108 ? "Some channels are in use. The Hail hops over them, so texts still get through, only slower at times." : look.power == 2 ? "Nothing in the way: your Hail reaches its furthest now." : "Nothing in the way.", F13, DIM, true) + 10;
  for (int i = 0; i < 50; i++) { int v = noise[i], h = !v ? 2 : v < -125 ? 3 : v > -60 ? 80 : 3 + (v + 125) * 77 / 65; g.rect(10 + i * 6, y + 80 - h, 5, h, !v ? CARD2 : v > -90 ? BAD : v > -105 ? HOT : GOOD); } g.rect(10, y + 82, 300, 1, CARD2); y += 86; g.text(10, y, "902 MHz", FAMILIES[look.family].r[0], DIM); { const Font& f = FAMILIES[look.family].r[0]; g.text(310 - widthOf("928 MHz", f), y, "928 MHz", f, DIM); } y += S() + 4;
  y += section(y, "Your friends"); bool any = false; char b[48], a[24];
  for (int i = 0; i < me.nContacts; i++) { const Contact& c = me.contacts[i]; if (c.state != FRIENDS) continue; any = true; int hh = 22 + L() + S(); face(38, y + hh / 2, 18, c); g.text(68, y + 9, titled(c).s, fit(titled(c).s, B16, 170), INK, 170); if (c.heard) { ago(hal.ms() - c.heardAt, a, 24); snprintf(b, 48, "%s, %d dBm", a, c.rssi); } else snprintf(b, 48, "Not heard yet"); g.text(68, y + 10 + L(), b, F13, DIM, 180);
    int bars = !c.heard ? 0 : c.rssi > -90 ? 5 : c.rssi > -105 ? 4 : c.rssi > -118 ? 3 : c.rssi > -128 ? 2 : 1; for (int k = 0; k < 5; k++) g.round(262 + k * 9, y + hh / 2 + 12 - 6 - k * 5, 6, 6 + k * 5, 2, k < bars ? bars > 2 ? GOOD : HOT : CARD2); g.rect(16, y + hh - 1, W - 32, 1, CARD); hit(0, y, W, hh, OPENCONTACT, c.number); y += hh; }
  if (!any) y += wrap(16, y + 4, 288, "Nobody yet", F16, DIM, true) + 12;
  snprintf(b, 48, "%u damaged packets put right", (unsigned)mended); y += wrap(16, y + 12, 288, b, F13, DIM, true) + 24; scrollMax = y + scroll - H; g.unclip();
}
static const struct { const char *name, *text; } TIPS_[] = {
  {"Swipe down for quick settings", "Put your finger on the top edge of any screen and pull down. Tapping the battery does the same. Push it up again, or tap below it, to close it."},
  {"Talk like a walkie-talkie", "Open a friend's chat and hold the Talk button on the side. They hear you a few seconds later, while you are still speaking. Let go so they can answer."},
  {"Get the furthest reach", "Hold the Hail upright with the antenna straight up and away from your body. A hilltop or an open field helps more than anything else. Trees, metal and cars cost the most. In Settings, Signal, set the radio power to Full."},
  {"No answer? Wait a little", "A text that does not arrive is kept, and goes out again by itself as soon as your friend is heard. One tick means it is on their Hail."},
  {"Other Hails pass it on", "Every Hail between you and your friend can carry your text further, without being able to read it. Leave \"Pass on for others\" on, and you help them too."},
  {"Quick texts for cold hands", "In a chat, tap Quick. One press sends \"On my way\" or \"Where are you?\". \"I need help\" also shares where you are for one hour."},
  {"Share where you are", "Open a friend and tap \"Share my location\". They see you move on their map. It stops by itself after the time you choose."},
  {"Compare the code once", "Open the friend on both Hails. If both show the same six digits, nobody sits in between. Tap the code to remember that you checked."},
  {"Find people nearby", "Under Friends, tap Nearby to see who is in range and visible. Turn off \"Nearby\" in the quick settings to stay hidden yourself."},
  {"Find each other", "Open a friend and tap \"Find them\". An arrow shows the way. The beeps get faster and higher as you come closer. Close by, turn round slowly with the Hail at your chest."},
  {"Which way do I look?", "With a compass in your Hail, the small arrow on your dot shows where you look. Tap the round button with the dot until the map turns with you."},
  {"How far does it reach?", "Open a friend and tap \"Range test\". Then walk: the Hail tries again and again, and the map shows where it worked and where it did not."},
  {"Mark a place", "On the map, hold your finger on a place until a pin drops. Tap Send to share it. A friend taps the text and sees the place on their map."},
  {"Find your way back", "The line on the map is the way you walked. Follow it back when the light goes. You can turn it off under Settings."},
  {"How long is it light?", "Under Settings, \"Time and sun\" shows sunrise and sunset where you are, without internet. It can also make the screen dark by itself in the evening."},
  {"Tap a message", "Tap a message, or hold your finger on it, to send it on to someone else or to all friends, to write it again, or to delete it."},
  {"Type less", "Tap a word over the keyboard to finish it. If your finger landed beside the right key, the word you meant is mostly there too. Two spaces make a full stop."},
  {"Is it the radio or the place?", "Under Settings, Signal shows how well you hear each friend and how busy the air is. A few steps to the side can change a lot."},
  {"Make the battery last", "Lower the light, and let the screen go dark sooner. After three minutes without use the Hail sleeps, and a friend's text still wakes it."},
  {"Switch it off", "Press the Power button for the screen. Hold it for three seconds to switch the Hail off. While it is off, nobody can reach you."},
  {"Text too small?", "Under Settings, \"Easier to use\" has bigger text, bold letters, stronger colours and a keyboard with big keys."},
  {"Keep your eyes used to the dark", "The theme \"Red night\" shows everything in red, the map too. Combine it with a low light."},
  {"Maps without internet", "Choose an area in the phone app and send it to the Hail over Wi-Fi. It stays on the memory card."},
  {"Do not rely on it alone", "This is a home-made radio. In an emergency use a phone or a satellite beacon if you can, and tell someone where you are going."}};
static constexpr int NTIPS = sizeof TIPS_ / sizeof *TIPS_;
void Ui::tipsPage() {
  header("Tips", true); area(H - TOP); int y = TOP - scroll;
  for (int i = 0; i < NTIPS; i++) { int hh = 24 + wrap(0, 0, 230, TIPS_[i].name, B16, INK, false); char b[4]; snprintf(b, 4, "%d", i + 1); g.disc(30, y + hh / 2, 14, CARD2); mid(16, y + hh / 2 - 14, 28, 27, b, FAMILIES[look.family].b[0], HOT); wrap(56, y + 12, 230, TIPS_[i].name, B16, INK, true); chevron(W - 22, y + hh / 2, false, DIM); g.rect(56, y + hh - 1, W - 56, 1, CARD); hit(0, y, W, hh, OPENTIP, i); y += hh; }
  scrollMax = y + scroll - H; g.unclip();
}
void Ui::tipPage() {
  char b[24]; snprintf(b, 24, "Tip %d of %d", tipN + 1, NTIPS); header(b, true); area(H - TOP - 72); int y = TOP + 20 - scroll; const Family& f = FAMILIES[look.family]; const Font &big = f.b[3 + (look.size == 2)], &txt = f.r[look.size ? 3 : 2];
  g.round(16, y, 40, 5, 2, HOT); y += 20; y += wrap(16, y, 288, TIPS_[tipN].name, big, INK, true) + 14; y += wrap(16, y, 288, TIPS_[tipN].text, look.bold ? f.b[look.size ? 3 : 2] : txt, INK, true) + 10; scrollMax = y + scroll - (H - 72); g.unclip();
  if (tipN) button(16, H - 58, 100, "Before", OPENTIP, tipN - 1, 1); button(tipN ? 124 : 16, H - 58, tipN ? 180 : 288, tipN + 1 < NTIPS ? "Next tip" : "Done", tipN + 1 < NTIPS ? OPENTIP : OPENTIPS, tipN + 1 < NTIPS ? tipN + 1 : 0);
}
// ------------------------------------------------------------------ the sheet with quick settings
void Ui::startSheet() { if (!under) under = (uint16_t*)malloc(W * H * 2); if (!over) over = (uint16_t*)malloc(W * SHEET * 2); sheetStale = true; edgeShown = 0; shade = 0; tilesMove = false; for (int i = 0; i < NTILES; i++) lit[i] = tileOn(i); }
void Ui::glide(int to) { edgeFrom = edge; edgeTo = to; glideAt = hal.ms(); int way = abs(to - edge); glideMs = look.calm || !over || !under ? 1 : 90 + way * 190 / SHEET; sheet = GLIDE; }
bool Ui::tileOn(int i) const { switch (i) { case 0: return !look.quiet; case 1: return look.quiet; case 2: return torch; case 3: return THEMES[look.theme].dark; case 4: return !me.clipMode; case 5: return me.sharingWith() > 0; case 6: return me.visible; default: return look.size > 0; } }
void Ui::tilePress(int i) {
  switch (i) {
    case 0: if (look.quiet) look.quiet = 0; else me.setVolume(me.volume + 1); break;
    case 1: look.quiet = !look.quiet; break;
    case 2: if (torch) torchOff(); else { torch = cover = true; sheet = SHUT; } break;
    case 3: { uint8_t t = look.theme; look.theme = look.other; look.other = t; if (THEMES[look.theme].dark == THEMES[t].dark) look.theme = THEMES[t].dark ? 4 : 0; applyLook(); break; }
    case 4: me.setClipMode(!me.clipMode); break;
    case 5: if (me.sharingWith()) { for (int k = 0; k < me.nContacts; k++) me.stopSharing(me.contacts[k].number); } else { open(FRIENDSP); sheetStale = true; glide(0); } break;
    case 6: me.setVisible(!me.visible); break;
    default: look.size = (look.size + 1) % 3; applyLook();
  }
  lookDirty = true; lookAt = hal.ms(); tilesMove = true; tileAt = lookAt; dirty = true;
}
void Ui::icon(int i, float x, float y, uint16_t c, uint16_t b) {      // about 24 x 24, in the middle of x, y
  auto arc = [&](float cx, float cy, float r, float w) { for (int k = -4; k < 4; k++) { float p = k * .2f, q = p + .2f; g.line(cx + r * cosf(p), cy + r * sinf(p), cx + r * cosf(q), cy + r * sinf(q), w, c); } };
  switch (i) {
    case 0: g.rect((int)x - 10, (int)y - 4, 6, 8, c); for (int k = 0; k < 7; k++) g.line(x - 4 + k, y - 4 - k, x - 4 + k, y + 4 + k, 1.2f, c); if (me.volume < 2) arc(x + 1, y, 6.5f, 2.2f); if (me.volume < 1) arc(x + 1, y, 11, 2.2f); break;
    case 1: g.disc(x, y, 10, c); g.disc(x + 5, y - 4, 9, b); break;                                    // moon
    case 2: g.round((int)x - 7, (int)y - 11, 14, 6, 2, c); for (int k = 0; k < 4; k++) g.line(x - 6 + k, y - 4 + k, x + 6 - k, y - 4 + k, 1.4f, c); g.round((int)x - 4, (int)y - 1, 8, 13, 2, c); g.disc(x, y + 3, 1.6f, b); break;
    case 3: g.disc(x, y, 11, c); g.disc(x, y, 8.6f, b); g.clip(g.cx0, g.cy0, (int)x - g.cx0, H); g.disc(x, y, 9, c); g.unclip(); break;
    case 4: g.round((int)x - 4, (int)y - 12, 8, 14, 4, c); g.line(x - 8, y - 2, x - 5, y + 4, 2.2f, c); g.line(x - 5, y + 4, x + 5, y + 4, 2.2f, c); g.line(x + 5, y + 4, x + 8, y - 2, 2.2f, c); g.line(x, y + 4, x, y + 10, 2.2f, c); g.line(x - 5, y + 10, x + 5, y + 10, 2.2f, c); break;
    case 5: g.disc(x, y - 3, 8, c); for (int k = 0; k < 10; k++) g.line(x - 6.5f + k * .65f, y + 1 + k, x + 6.5f - k * .65f, y + 1 + k, 1.4f, c); g.disc(x, y - 3, 3, b); break;
    case 6: g.disc(x - 5, y - 4, 4.4f, c); g.disc(x + 6, y - 5, 3.6f, c); g.round((int)x - 12, (int)y + 2, 14, 10, 5, c); g.round((int)x + 3, (int)y + 1, 9, 9, 4, c); break;
    default: { const Family& f = FAMILIES[look.family]; g.text((int)x - 12, (int)y - 4, "A", f.b[0], c); g.text((int)x - 3, (int)y - 14, "A", f.b[3], c); }
  }
}
void Ui::tileAtlas(int i, bool) {
  static const char* N[] = {"Sound", "Quiet mode", "Torch", "Dark", "Talk", "Location", "Nearby", "Text size"}; int x = 10 + (i & 1) * 152, y = 104 + i / 2 * 64; char b[20];
  const char* v = i == 0 ? look.quiet ? "Off" : me.volume == 0 ? "Loud" : me.volume == 1 ? "Middle" : "Quiet" : i == 1 ? look.quiet ? "On" : "Off" : i == 2 ? lamp ? torch ? "On" : "Off" : "White screen" : i == 3 ? THEMES[look.theme].name : i == 4 ? me.clipMode ? "Message" : "Live" : i == 6 ? me.visible ? "Visible" : "Hidden" : look.size == 0 ? "Normal" : look.size == 1 ? "Large" : "Largest";
  if (i == 5) { if (int k = me.sharingWith()) { snprintf(b, 20, "Shared with %d", k); v = b; } else v = "Not shared"; }
  int k = (int)(lit[i] * 32 + .5f); bool p = isDown(TILEA, i); uint16_t bg = mix(CARD2, HOT, k), fg = mix(INK, ONHOT, k), soft = mix(DIM, ONHOT, k); if (p) bg = mix(bg, fg, 5);
  g.unclip(); g.rect(x, y, 148, 56, CARD); g.round(x, y, 148, 56, look.shape == 1 ? 28 : look.shape == 2 ? 4 : 18, bg); icon(i, x + 26, y + 28, fg, bg);
  const Family& f = FAMILIES[look.family]; int z = look.size > 1 ? 1 : look.size; const Font &a = fit(N[i], f.b[1 + z], 92), &c = fit(v, f.r[z], 92); int t = y + (56 - a.line - c.line) / 2 + 1; g.text(x + 48, t, N[i], a, fg, 94); g.text(x + 48, t + a.line, v, c, soft, 94);
}
void Ui::slider(int y) {
  g.unclip(); g.rect(10, y, 300, 46, CARD); int r = look.shape == 1 ? 23 : look.shape == 2 ? 4 : 16, w = 46 + (look.light - 5) * 254 / 95; g.round(10, y, 300, 46, r, CARD2); g.clip(10, y, w, 46); g.round(10, y, 300, 46, r, HOT); g.unclip(); float cx = 33, cy = y + 23; g.disc(cx, cy, 5.5f, ONHOT); for (int k = 0; k < 8; k++) { float a = k * .7854f; g.line(cx + 8.5f * cosf(a), cy + 8.5f * sinf(a), cx + 11 * cosf(a), cy + 11 * sinf(a), 2, ONHOT); }
  char b[12]; snprintf(b, 12, "%d%%", look.light); const Font& f = FAMILIES[look.family].b[1]; bool in = w > 108; g.text(in ? 54 : 10 + w + 10, y + 13, b, f, in ? ONHOT : INK);
}
void Ui::slide(int x) { int v = 5 + (x - 33) * 95 / 254; v = v < 5 ? 5 : v > 100 ? 100 : v; if (v == look.light) return; look.light = v; lookDirty = true; lookAt = hal.ms(); sliderStale = true; }
void Ui::battIcon(int x, int y) { uint16_t c = charging ? GOOD : battery < 15 ? BAD : INK; g.round(x, y, 26, 14, 3, c); g.rect(x + 26, y + 4, 2, 6, c); g.round(x + 2, y + 2, 22, 10, 1, CARD); int w = battery * 20 / 100; if (w > 20) w = 20; g.rect(x + 3, y + 3, w, 8, c); }
void Ui::renderSheet() {
  uint16_t* was = g.px; if (over) g.px = over; g.unclip(); g.rect(0, 0, W, SHEET, CARD); nHits = 0; char b[24], tm[12]; const Family& f = FAMILIES[look.family]; const Font& bold = f.b[look.size ? 2 : 1]; int z = look.size ? 1 : 0; bool clock = clockText(hal.epoch(), tm);
  hit(0, SHEET, W, H - SHEET, SHUTSHEET); int x = W - 14; if (battery) { x -= 28; battIcon(x, 17); snprintf(b, 24, "%d%%", battery); x -= widthOf(b, f.r[z]) + 6; g.text(x, 25 - f.r[z].line / 2, b, f.r[z], charging ? GOOD : battery < 15 ? BAD : DIM); }
  x -= 18; g.disc(x + 5, 24, 5, me.fix.ok ? GOOD : CARD2); g.disc(x + 5, 24, 2, CARD); if (phone) { x -= 18; g.round(x, 15, 11, 18, 2, GOOD); g.rect(x + 2, 18, 7, 11, CARD); }
  if (banner[0]) g.text(14, 25 - bold.line / 2, banner, bold, bannerKind == 1 ? GOOD : HOT, x - 22); else { int e = g.text(14, 25 - bold.line / 2, clock ? tm : me.name[0] ? me.name : "Hail 915", bold, INK, x - 22); if (clock) strcpy(b, me.name[0] && widthOf(me.name, f.r[0]) < 100 ? me.name : ""); else numberText(me.number, b); if (*b && me.name[0] && e + 8 + widthOf(b, f.r[0]) < x - 8) g.text(e + 8, 25 - f.r[0].line / 2 + 1, b, f.r[0], DIM); }
  slider(48); hit(0, 46, W, 54, BRIGHT); for (int i = 0; i < NTILES; i++) { if (!tilesMove) lit[i] = tileOn(i); tileAtlas(i, false); hit(8 + (i & 1) * 152, 102 + i / 2 * 64, 152, 62, TILEA, i); }
  button(10, 361, 148, "Settings", OPENSET, 0, 1); button(162, 361, 148, "Tips", OPENTIPS, 0, 1); g.px = was;
}
void Ui::compose(int a, int b) {                         // lines a to b: the sheet, its rounded lower edge, and the page under it
  if (a < 0) a = 0; if (b > H) b = H; uint16_t* px = g.px; const int s = shade; auto dimmed = [s](uint16_t c) { return !s ? c : s == 1 ? mix(c, 0, 8) : (uint16_t)((c >> 1) & 0x7BEF); };
  for (int y = a; y < b; y++) {
    uint16_t* d = px + y * W; const uint16_t* u = under + y * W; int j = y - (edge - CAP);
    if (j < 0) { memcpy(d, over + y * W, W * 2); continue; }
    if (y >= edge) { if (!s) memcpy(d, u, W * 2); else for (int x = 0; x < W; x++) d[x] = dimmed(u[x]); continue; }
    float in = CAP - sqrtf(CAP * (float)CAP - (j + .5f) * (j + .5f)); int n = (int)in, part = 32 - (int)((in - n) * 32); for (int x = 0; x < n; x++) { d[x] = dimmed(u[x]); d[W - 1 - x] = dimmed(u[W - 1 - x]); } d[n] = mix(dimmed(u[n]), CARD, part); d[W - 1 - n] = mix(dimmed(u[W - 1 - n]), CARD, part); for (int x = n + 1; x < W - 1 - n; x++) d[x] = CARD;
    if (j >= 9 && j < 14) { int e = j == 9 || j == 13 ? 2 : 0; for (int x = W / 2 - 22 + e; x < W / 2 + 22 - e; x++) d[x] = DIM; }
  }
}
bool Ui::drawSheet(uint32_t now) {
  if (!over || !under) {                                 // no memory for the moving pictures: without them
    if (sheet == GLIDE || sheet == PULL) { if (sheet == GLIDE && !edgeTo) { sheet = SHUT; edge = 0; dirty = true; return draw(); } edge = SHEET; if (sheet == GLIDE) sheet = OPEN; } tilesMove = false; if (!dirty && !sheetStale && !sliderStale) return false;
    dirty = sheetStale = sliderStale = false; renderPage(); roll = Roll(); renderSheet(); top = 0; bottom = H; return true; }
  int a = H, b = 0; auto need = [&](int p, int q) { if (p < a) a = p; if (q > b) b = q; };
  if (sheetStale) {                                      // the page under it has changed as well
    Hit kept = pressed >= 0 ? hits[pressed] : Hit{}; bool had = pressed >= 0; pressed = -1; renderPage(); roll = Roll(); memcpy(under, g.px, W * H * 2); renderSheet(); if (had) for (int i = nHits - 1; i >= 0; i--) if (hits[i].act == kept.act && hits[i].arg == kept.arg) { pressed = i; break; }
    sheetStale = dirty = sliderStale = false; need(0, H); now = hal.ms(); if (edge == 0 && sheet == GLIDE) glideAt = now; pulledAt = now; }
  else if (dirty && sheet == OPEN) { dirty = false; int p = pressed; renderSheet(); pressed = p; sliderStale = false; need(0, SHEET); }
  if (sliderStale) { uint16_t* was = g.px; g.px = over; slider(48); g.px = was; sliderStale = false; need(48, 94); }
  if (tilesMove) {                                       // a tile fades from one colour to the other
    float step = look.calm ? 1 : (now - tileAt) / 140.f; tileAt = now; bool more = false; uint16_t* was = g.px; g.px = over; for (int i = 0; i < NTILES; i++) { float to = tileOn(i), d = to - lit[i]; if (d == 0) continue; lit[i] = fabsf(d) <= step ? to : lit[i] + (d > 0 ? step : -step); more |= lit[i] != to; tileAtlas(i, true); int y = 104 + i / 2 * 64; need(y, y + 56); } g.px = was; tilesMove = more; }
  if (sheet == GLIDE) { float t = (now - glideAt) / (float)glideMs; if (t >= 1) { edge = edgeTo; if (!edge) { sheet = SHUT; dirty = true; compose(0, H); top = 0; bottom = H; return true; } sheet = OPEN; } else { t = 1 - t; edge = edgeTo + (int)((edgeFrom - edgeTo) * t * t * t); } }
  if (sheet == PULL && edge != edgeTo) { float k = (now - pulledAt) / 14.f; int d = edgeTo - edge, m = (int)(d * (k > 1 ? 1 : k)); edge += m ? m : d > 0 ? 1 : -1; if (look.calm) edge = edgeTo; } pulledAt = now;      // between two readings of the finger it moves on
  int dark = sheet == OPEN ? look.calm || shade ? 2 : 1 : 0; if (dark != shade) { shade = dark; need(edge - CAP, H); }
  if (edge != edgeShown) { int lo = edge < edgeShown ? edge : edgeShown, hi = edge > edgeShown ? edge : edgeShown; need(lo - CAP, hi); edgeShown = edge; }
  if (a >= b) return false; if (a < 0) a = 0; compose(a, b); top = a; bottom = b; return true;
}
// ------------------------------------------------------------------
bool Ui::draw() {
  roll = Roll();
  uint32_t now = hal.ms(); if (!me.ready() && page != SETUP && page != OWNNUM && !(page >= SETTINGS && page != QUICKP)) { page = SETUP; edit[0] = 0; shift = true; dirty = true; } if (me.ready() && page == SETUP) { page = tab = CHATS; dirty = true; }     // named on the phone
  if (down && !drag && pressed >= 0 && pressed < nHits && hits[pressed].act == BACKSP && now - heldAt >= (held ? 80u : 500u)) { held = true; heldAt = now; doit(BACKSP, 0); }
  int un = waiting(); if (un > unreadWas) { if (!look.quiet) io.buzz(); remindAt = now | 1; reminded = 0; } unreadWas = un; remind(); if (lookDirty && now - lookAt > 1500) keepNow(); follows(); daylight(now); if (trackDirty && now - trackAt > 300000) keepNow();
  if (page == MAP && sheet == SHUT && down && !drag && !held && pressed < 0 && now - heldAt >= 600) { held = true; double kx = mx, ky = my, s = 256.0 * (1 << mz); double wa, wb; toWorld(downX - W / 2, downY - (H - BAR) / 2, wa, wb); mx += wa / s; my += wb / s; double n = 3.141592653589793 * (1 - 2 * my); track.pinLat = (int32_t)(atan(sinh(n)) * 57.29577951308232 * 1e7); track.pinLon = (int32_t)((mx - .5) * 3.6e9); mx = kx; my = ky; if (abs(track.pinLat) < 850000000 && abs(track.pinLon) < 1800000000) track.pin = pinOpen = true; pick = 0; trackDirty = true; trackAt = now; dirty = true; pull = false; if (!look.quiet) io.click(); }      // held on the map: a pin
  if (page == CHAT && sheet == SHUT && down && !drag && !held && pressed >= 0 && pressed < nHits && (hits[pressed].act == BUBBLE || hits[pressed].act == PLAY || hits[pressed].act == SHOWPIN) && now - heldAt >= 450) { int i = hits[pressed].arg; if (i >= 0 && i < me.nMessages) { held = true; openMenu(i); if (!look.quiet) io.click(); } }      // held on a message: what can be done with it
  if (sure && now - sureAt > 4000) { sure = false; dirty = true; }
  if (speed != 0) { float dt = now - scrollAt; if (dt >= 5) { scrollAt = now; int to = scroll + (int)(speed * dt + (speed > 0 ? .5f : -.5f)); speed *= expf(-dt / 280); if (to < 0) to = 0; if (to > scrollMax) to = scrollMax; if (to == scroll || fabsf(speed) < .03f) speed = 0; if (to != scroll) { scroll = to; stick = scroll >= scrollMax; dirty = true; } } }
  bool news = me.changed != seen || now - drawnAt > 5000; if (me.changed != seen) seen = me.changed; if (news) { drawnAt = now; dirty = true; if (sheet == OPEN) sheetStale = true; }
  if (mapNote && (int32_t)(now - mapNoteEnd) >= 0) { mapNote = nullptr; dirty |= page == MAP; }
  if (cover) {
    if (!dirty) return false; dirty = false; g.unclip(); g.rect(0, 0, W, H, lamp ? BG : 0xFFFF);
    g.round(W - 168, 14, 154, 68, 20, onCover == 1 ? lamp ? mix(HOT, BG, 8) : rgb(0x505050) : lamp ? HOT : rgb(0x141414)); mid(W - 164, 14, 146, 68, "Turn off", B22, lamp ? ONHOT : 0xFFFF);      // for whoever sees it the first time. A tap anywhere does it, and so does Talk
    if (lamp) { g.disc(W / 2, 214, 30, CARD2); icon(2, W / 2, 214, HOT, CARD2); mid(20, 280, W - 40, 40, "The torch is on", B22, INK); mid(16, 322, W - 32, 30, "Talk turns it off too", F16, DIM); g.round(16, H - 84, W - 32, 68, 20, onCover == 2 ? mix(CARD2, INK, 6) : CARD2); mid(24, H - 84, W - 48, 68, "Leave it on, go back", B16, INK); }
    top = 0; bottom = H; return true; }
  if (code >= 0 && sheet != SHUT) { sheet = SHUT; dirty = true; }
  if (sheet != SHUT) return drawSheet(now);
  if (mapMore && page == MAP) dirty = true;
  if (!dirty) return false; dirty = false; drawnAt = now; top = 0; bottom = H; renderPage(); return true;
}
void Ui::renderPage() {
  areaB = 0; int keep = pressed; Hit kept = keep >= 0 ? hits[keep] : Hit{0, 0, 0, 0, 0, 0}; nHits = 0; g.unclip(); if (page != MAP) g.rect(0, 0, W, H, BG);
  if (code >= 0) {
    g.rect(0, 0, W, H, BG); char b[12]; snprintf(b, sizeof b, "%03d %03d", code / 1000, code % 1000); mid(8, 126, W - 16, 36, "Connect a phone", B22, INK); g.text((W - widthOf(b, B34)) / 2, 205, b, B34, HOT);
    wrap(40, 285, 240, "Type this code on your phone. If you are not connecting one, ignore it.", F16, DIM, true); return;
  }
  own = false; if (keep >= 0) { hits[71] = kept; pressed = 71; } if (page == SETUP || page == NAME || page == ADD || page == OWNNUM || page == QUICKP) scrollMax = 0;
  switch (page) { case SETUP: setup(); break; case OWNNUM: ownNumber(); break; case CHATS: chats(); break; case FRIENDSP: friends(); break; case MAP: map(); break; case ME: mePage(); break; case CHAT: chat(); break; case CONTACT: contact(); break; case ADD: add(); break; case NAME: nameIt(); break; case NEARBYP: nearbyPage(); break; case SHARE: sharePage(); break; case SETTINGS: settingsPage(); break; case QUICKP: quickPage(); break; case LOOKP: lookPage(); break; case EASY: easyPage(); break; case TIPS: tipsPage(); break; case TIP: tipPage(); break; case AIR: airPage(); break; case SUNP: sunPage(); break; case TRIALP: trialPage(); break; case FIND: findPage(); break; case COMPASSP: compassPage(); break; case PINP: pinPage(); break; }
  if (scrollMax < 0) scrollMax = 0; if (scroll > scrollMax) { scroll = scrollMax; pressed = keep; if (keep >= 0) hits[keep] = kept; return renderPage(); }      // the page has become shorter: once more, from the right place
  // Whatever does not show by itself that it is being pressed gets a tint in its own shape
  if (keep >= 0) { pressed = -1; for (int i = nHits - 1; i >= 0; i--) if (hits[i].act == kept.act && hits[i].arg == kept.arg) { const Hit& h = hits[i]; bool here = downX >= h.x && downX < h.x + h.w && downY >= h.y && downY < h.y + h.h; if (here || pressed < 0) pressed = i; if (here) break; } }
  if (down && !own && pressed >= 0 && hits[pressed].act != NOTHING && hits[pressed].act != UNFOLD) { const Hit& h = hits[pressed]; tint(h.x, h.y, h.w, h.h, h.w == W ? 0 : rad(12)); }
  if (banner[0]) { uint16_t c = bannerKind == 0 ? HOT : bannerKind == 1 ? GOOD : CARD2; g.rect(0, 0, W, TOP - 4, c); mid(4, 0, W - 8, TOP - 4, banner, B16, bannerKind == 2 ? INK : bannerKind == 1 ? BG : ONHOT); }
  { uint32_t key = (uint32_t)page << 24 ^ who * 40503u ^ (uint32_t)scrollMax << 3 ^ areaB ^ tipN << 20; roll.fresh = page != rollPage; roll.a = TOP; roll.b = areaB; roll.by = areaB && key == rollKey ? scroll - rollAt : 0; rollKey = key; rollPage = page; rollAt = scroll; }
}
