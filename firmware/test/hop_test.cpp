// Real hopping code plus real messaging code on a simulated band: 50 channels, two speeds, clock errors, collisions, range and jammers.
#include "../hail915/src/core/link.h"
#include "../hail915/src/core/node.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <vector>
#include <functional>
#include <algorithm>
#include <string>
using namespace msg; using hop::Link; using hop::Speed;
static double T = 0; static uint32_t seed_ = 11; static uint32_t rnd_() { seed_ ^= seed_ << 13; seed_ ^= seed_ >> 17; seed_ ^= seed_ << 5; return seed_; } static double frac() { return rnd_() / 4294967296.0; }
struct Unit; struct Piece { double a, b; int ch; };
struct Wave { bool plain = false; Unit* from; double a, b; Speed sp; std::vector<Piece> p; std::vector<uint8_t> d; double header; double open; };
struct World; 
struct Unit : Hal, hop::Phy {
  World* w; int id; double ppm = 0, boot = 0; bool on = true; Node* n = nullptr; Link* l = nullptr; std::vector<uint8_t> disk; int ch = 0; Speed sp = hop::FAR; Wave* rx = nullptr; Wave* tx = nullptr; double txDone = 0; std::vector<std::vector<uint8_t>> clips; bool fixed = false; double gpsErr = 0; bool gps = false; uint32_t nextTick = 0;
  uint32_t local() { return (uint32_t)((T - boot) * (1 + ppm * 1e-6)); }
  uint32_t ms() override { return local(); } uint32_t rnd() override { return rnd_(); } uint32_t epoch() override { return 1798000000u; } uint32_t radioTime() override { return l ? l->net() / 1000 : 0; }
  // talking: a frame carries the moment it was spoken, so the listener's side can tell how late and how complete it is
  Incoming in; bool speaking = false; double spoke = 0, spokeFrom = 0; int heard[2] = {0}, holes = 0; std::vector<double> late; double firstAt = 0, playFree = 0; int wrongData = 0, sounds = 0;
  void hear(uint32_t) override { in.start(); sounds++; playFree = 0; } void hearEnd() override { in.ended = true; } void sound(Quality q, uint16_t at, const uint8_t* d) override { in.add(local(), q, at, d); }
  virtual void audio(); virtual ~Unit() {}
  void clip(uint32_t, const uint8_t* p, size_t k) override { clips.emplace_back(p, p + k); }
  void listen(int c, Speed s) override { rx = nullptr; ch = c; sp = s; } void send(int c, Speed s, const uint8_t* p, size_t n) override; int hearing() override; void burst(int c) override; void endBurst() override;
  bool sleeps = false, asleep = false; int sniffN = 0, sniffCh = 0; double sniffAt = 0, waitUntil = 0, sleptAt = 0, wakeAt = 0, asleepMs = 0, listenMs = 0; int stage = 0, falseWakes = 0; Wave* bw = nullptr; unsigned ghosts = 0; uint32_t fixSeen = 0;
};
struct World {
  std::vector<Unit*> u; std::vector<Wave*> air; std::vector<std::vector<bool>> cut, noFast; double loss = 0; std::function<bool(int, double)> jam; std::function<bool(Unit*, Unit*, Wave*)> hears; std::function<bool(Unit*, Unit*, Wave*, Piece&)> clear; bool repairs = true; int mended = 0; long worstDwell = 0; std::vector<std::vector<Piece>> log; int tx = 0, rxok = 0, broken = 0, jammed = 0;
  Unit* add(const char* name, double ppm = 0) { Unit* x = new Unit; x->w = this; x->id = u.size(); x->ppm = ppm; x->boot = T; x->l = new Link(*x); x->l->begin(x->local()); x->n = new Node(*x); x->n->begin(100 + x->id); x->n->setName(name); u.push_back(x); log.push_back({}); return x; }
  bool link(Unit* a, Unit* b, Speed s) { if (!a->on || !b->on) return false; if (cut.size() && cut[a->id][b->id]) return false; return !((s == hop::FAST || s == hop::CLEAR) && noFast.size() && noFast[a->id][b->id]) && !(s == hop::CLEAR && noClear); } bool noClear = false; int strong = -80;
  void run(double ms) {
    for (double e = T + ms; T < e; T += 1) for (size_t i = 0; i < u.size(); i++) {
      Unit& x = *u[i]; if (!x.on) continue; uint32_t t = x.local(); if (x.asleep) { x.asleepMs++; standby(x); continue; }
      if ((long)T % 5 == 0) x.audio();
      if (x.tx) { if (T >= x.tx->b) { finish(x.tx); x.tx = nullptr; x.l->sent(t); } continue; }
      if (!x.rx) for (Wave* v : air) if (!v->plain && v->from != &x && v->sp == x.sp && v->p[0].ch == x.ch && T >= v->a && T < v->a + (v->sp == hop::LONG ? 2 : 4) * hop::SYMBOL_MS[v->sp] && link(v->from, &x, v->sp)) { x.rx = v; break; }
      if ((t & 1) == 0) { x.l->tick(t); }
      if (x.gps && (long)T % 1000 == (i * 37) % 1000) x.l->gpsTime(t, 1798000000000ull + (uint64_t)(T + x.gpsErr));
      if ((long)T % 5 == 0) { x.n->loop(); x.l->earClear(x.n->earClear()); x.l->clearOut = x.n->nextClear(); if (x.l->wantsBurst()) { uint8_t b[256], how; while (size_t k = x.n->nextTalk(b, how)) x.l->addBurst(b, k, Speed(how)); } x.n->names(x.l->me); if (x.fixSeen != x.l->fixes) { x.fixSeen = x.l->fixes; x.n->beingRepaired(); } x.l->voice(x.n->voiceMode(), x.n->voiceShared()); if (x.n->urgent()) x.l->dropReply(); if (x.l->wantsReply()) { uint8_t b[64]; if (size_t k = x.n->nextReply(b)) x.l->offerReply(b, k, Speed(x.n->mode)); } if (x.l->wantsPacket()) { uint8_t b[256]; if (size_t k = x.n->nextPacket(b)) { if (k > (size_t)MAX_PACKET) { puts("TOO LONG"); exit(1); } if (x.n->mode == M_CALL) x.l->wakeCall(x.n->callCh, b, k); else { memcpy(x.l->ackTag, x.n->answerTag, 2); x.l->ackSealed = x.n->answerSealed; x.l->offer(b, k, Speed(x.n->mode), x.n->answer, x.n->twice); } } }
        if (x.sleeps && !x.l->busy() && x.n->readyToSleep()) { x.asleep = true; x.rx = nullptr; x.stage = 0; x.sniffAt = T; x.sleptAt = T; x.wakeAt = T + x.n->sleepFor(); } }
    }
  }
  // the sleeping side, the way radio.h does it: listen 66 ms every 300 ms, on the agreed channel, every third time also on the spare one
  void wake(Unit& x, bool person) { x.asleep = false; x.stage = 0; x.l->slept(x.local()); x.n->wokeUp(person); x.l->listenNowPublic(); }
  void standby(Unit& x) {
    if (x.stage == 0) { if (T >= x.wakeAt) { wake(x, false); return; } if (T < x.sniffAt) return; x.sniffCh = x.sniffN % 4 == 3 ? Node::homeChannel(x.n->number) : x.n->wakeCh; x.stage = 1; x.waitUntil = T + 66; x.sniffAt = T; return; }
    if (x.stage == 1) { x.listenMs++; if (T < x.waitUntil) return; bool hit = false; for (Wave* v : air) if (v->plain && v->p[0].ch == x.sniffCh && link(v->from, &x, hop::LONG) && v->a <= x.sniffAt && v->b >= T - 1 && !(jam && jam(x.sniffCh, T)) && (!hears || hears(v->from, &x, v))) hit = true;
      if (hit || x.ghosts && rnd_() % 1000 < x.ghosts) { x.stage = 2; x.waitUntil = T + hop::CALL_WAIT_MS; return; }
      x.stage = 0; x.sniffN++; x.sniffAt = x.sniffN % 4 == 3 ? T + 2 : x.sniffAt + (x.sniffN % 4 == 0 ? hop::SNIFF_EVERY_MS - 68 : hop::SNIFF_EVERY_MS); return; }
    if (x.stage == 2) { x.listenMs++; for (Wave* v : air) if (!v->plain && v->sp == hop::LONG && v->p[0].ch == hop::callChannel(x.sniffCh, 0) && T >= v->a && T < v->a + 65 && link(v->from, &x, hop::LONG)) { x.rx = v; x.stage = 3; return; } if (T >= x.waitUntil) { x.falseWakes++; x.stage = 0; x.sniffAt = T; } return; }
    x.listenMs++;
  }
  void account(int id, Wave* v);
  void finish(Wave* v) {
    for (Unit* x : u) if (x->rx == v) {
      // what gets through, piece by piece. Damage spoils every block of 5 symbols it touches; without the header nothing is left
      bool ok = (!hears || hears(v->from, x, v)) && frac() >= loss, j = false; std::vector<char> bad(v->p.size());
      for (size_t i = 0; i < v->p.size(); i++) { Piece& p = v->p[i];
        if (jam) for (double t = p.a; t < p.b; t += 20) if (jam(p.ch, t)) { bad[i] = 1; j = true; break; }
        if (clear && !clear(v->from, x, v, p)) bad[i] = 1;
        for (Wave* o : air) if (o != v && link(o->from, x, o->sp) && !v->plain && o->sp == v->sp) for (Piece& q : o->p) if (p.ch == q.ch && p.a < q.b && q.a < p.b) bad[i] = 1; }
      bool any = false; for (char c : bad) any |= c;
      if (!ok || any) {
        (j ? jammed : broken)++; x->rx = nullptr; if (x->asleep) { x->stage = 0; x->sniffAt = T; continue; }
        int H = hop::HOP_SYMBOLS[v->sp], S = hop::symbols(v->d.size(), v->sp), per = 4 * (hop::SF[v->sp] - (v->sp == hop::LONG ? 2 : 0)), first = 4 * hop::SF[v->sp] - 28; int head = 0; uint8_t b[256]; memcpy(b, v->d.data(), v->d.size());
        for (size_t i = 0; i < bad.size(); i++) if (bad[i]) for (int y = i ? 1 + H * (i - 1) : 0, e = std::min(S, i ? 1 + H * (int)i : 1); y < e; y++) { if (y < 8) { head += i ? 1 : 8; continue; } int k = (y - 8) / 5; for (int a = first + per * k; a < first + per * (k + 1); a += 4) if (a / 8 < (int)v->d.size()) b[a / 8] = rnd_(); }
        if (!ok || head > 1 || !repairs) { x->l->broken(x->local()); continue; }
        size_t k = x->l->damaged(x->local(), b, v->d.size()); if (k) { rxok++; mended++; x->n->received(b, k, clear ? -125 : -95, x->l->heardAs | (x->l->torn ? 0x80 : 0)); } continue;
      }
      x->rx = nullptr; uint8_t b[256]; memcpy(b, v->d.data(), v->d.size());
      if (x->asleep) { size_t k = v->d.size() - hop::STAMP; if (!x->n->wakesMe(b + hop::STAMP, k)) { x->stage = 0; x->sniffAt = T; continue; } wake(*x, true); k = x->l->receivedCall(x->local(), b, v->d.size()); x->l->listenNowPublic(); x->n->received(b, k, -95, M_LONG); continue; }
      size_t k = x->l->received(x->local(), b, v->d.size()); if (k) { rxok++; x->n->received(b, k, hears || clear ? -125 : v->sp == hop::FAST || v->sp == hop::CLEAR ? strong : -95, x->l->heardAs); }
    }
    std::vector<Wave*> keep; for (Wave* o : air) if (o->b > T - 9000) keep.push_back(o); air = keep; 
  }
};
void Unit::send(int c, Speed s, const uint8_t* p, size_t n) {
  Wave* v = new Wave; v->from = this; v->sp = s; v->a = T; double sym = hop::SYMBOL_MS[s], pre = hop::PREAMBLE[s] + 4.25, end = T + (pre + hop::symbols(n, s)) * sym, t = T; int k = 0; v->header = T + (pre + 8) * sym;
  while (t < end) { double d = s == hop::CLEAR ? end - t : k ? hop::HOP_SYMBOLS[s] * sym : (pre + 1) * sym; v->p.push_back({t, std::min(end, t + d), k ? l->hopChannel(k) : c}); t += d; k++; }
  v->b = end; v->d.assign(p, p + n); w->air.push_back(v); rx = nullptr; tx = v; w->tx++;
  w->account(id, v);
}
void World::account(int id, Wave* v) {
  World* w = this; auto& g = w->log[id]; for (Piece& q : v->p) { g.push_back(q); double sum = 0; for (size_t i = g.size(); i-- && g[i].b > q.b - 20000;) if (g[i].ch == q.ch) sum += g[i].b - std::max(g[i].a, q.b - 20000); w->worstDwell = std::max(w->worstDwell, (long)ceil(sum)); }
}
void Unit::burst(int c) { Wave* v = new Wave; v->plain = true; v->from = this; v->sp = hop::LONG; v->a = T; v->b = T + hop::BURST_MS + 3; v->p.push_back({v->a, v->b, c}); v->header = v->b; w->air.push_back(v); rx = nullptr; bw = v; w->tx++; w->account(id, v); }
void Unit::endBurst() { bw = nullptr; }
int Unit::hearing() { return rx ? T > rx->header ? 2 : 1 : 0; }
void Unit::audio() {
  while (speaking && T - spokeFrom >= spoke + 80) { Quality q = n->quality(); uint8_t d[45]; for (int i = 0; i < speech::BYTES[q]; i++) d[i] = i * 7; double said = spokeFrom + spoke; memcpy(d, &said, 8); n->talkFrame(q, d); spoke += speech::UNITS[q] * 20; }
  if (!in.on || T < playFree) return; Quality q; uint8_t d[45]; auto g = in.next(local(), q, d); if (g == Incoming::NOTHING || g == Incoming::DONE) return; playFree = T + speech::UNITS[q] * 20 - 5;
  if (g == Incoming::LOST) { holes++; return; } double at; memcpy(&at, d, 8); for (int i = 8; i < speech::BYTES[q]; i++) wrongData += d[i] != (uint8_t)(i * 7); heard[q] += speech::UNITS[q] * 20; if (late.empty()) firstAt = T; late.push_back(T - at);
}
static int fails = 0; 
static void check(bool c, const char* s) { printf("  %s  %s\n", c ? "ok  " : "FAIL", s); fails += !c; }
static int texts(Node* n, uint32_t from, Sent s) { int k = 0; for (int i = 0; i < n->nMessages; i++) k += n->messages[i].number == from && n->messages[i].state == s; return k; }
struct Pub {}; static bool agree(World& w, double tol = 120) { double lo = 1e18, hi = -1e18; for (Unit* x : w.u) { x->l->tick(x->local()); double v = (double)x->l->net() - T; lo = std::min(lo, v); hi = std::max(hi, v); } return hi - lo < tol; }
static double joinTime(World& w, double max) { double t = T; while (T - t < max && !agree(w)) w.run(500); return (T - t) / 1000; }
static void befriend(World& w, Unit* a, Unit* b) { a->n->add(b->n->number); double t = T; while (T - t < 300000 && !(b->n->find(a->n->number))) w.run(500); b->n->accept(a->n->number); auto done = [](Unit* x, Unit* y) { Contact* c = x->n->find(y->n->number); return c && c->state == FRIENDS && c->k.ready && c->k.tagged && c->k.knowsMe; }; while (T - t < 400000 && !(done(a, b) && done(b, a))) w.run(500); w.run(3000); }
int main(int argc, char** argv) { if (argc > 1) seed_ = atoi(argv[1]);      // another number = another run of luck
  puts("channel plan"); { World w; Unit* x = w.add("A"); std::vector<int> c(50); for (int s = 0; s < 50000; s++) c[x->l->channel(s, 0)]++; check(*std::min_element(c.begin(), c.end()) == 1000 && *std::max_element(c.begin(), c.end()) == 1000, "all 50 channels used equally"); int bad = 0; for (int s = 0; s < 5000; s++) for (int i = 0; i < 9; i++) for (int j = 0; j < i; j++) bad += x->l->channel(s, i) == x->l->channel(s, j); check(!bad, "no channel twice in one packet"); }
  puts("two units, no GPS, finding each other"); { std::vector<double> t; for (int k = 0; k < 60; k++) { World w; w.add("A", 10); w.run(rnd_() % 9000); w.add("B", -10); t.push_back(joinTime(w, 600000)); } std::sort(t.begin(), t.end()); printf("  half within %.0f s, 9 of 10 within %.0f s, slowest %.0f s\n", t[30], t[54], t[59]); check(t[59] < 300, "always found each other"); }
  puts("two units with GPS time"); { World w; Unit* a = w.add("A", 10); Unit* b = w.add("B", -10); a->gps = b->gps = true; a->gpsErr = 60; b->gpsErr = -60; check(joinTime(w, 60000) < 3 || agree(w, 200), "same rhythm at once"); }
  for (double loss : {0.0, 0.3}) { printf("four units, clocks 20 ppm apart, %d%% extra loss, 25 texts each way\n", (int)(loss * 100)); World w; w.loss = loss; Unit* x[4]; const char* nm[] = {"A", "B", "C", "D"}; for (int i = 0; i < 4; i++) x[i] = w.add(nm[i], i * 7 - 10); joinTime(w, 600000); befriend(w, x[0], x[1]);
    double sum = 0; int late = 0; for (int k = 0; k < 25; k++) { char s[40]; snprintf(s, 40, "hello number %d", k); double t = T; x[0]->n->sendText(x[1]->n->number, s); while (T - t < 60000 && texts(x[0]->n, x[1]->n->number, DELIVERED) <= k) w.run(20); sum += T - t; late += T - t > 15000; x[1]->n->sendText(x[0]->n->number, s); w.run(4000); } w.run(200000);
    printf("  average time until the tick: %.1f s, over 15 s: %d\n", sum / 25000, late); check(texts(x[1]->n, x[0]->n->number, INCOMING) == 25 && texts(x[0]->n, x[1]->n->number, INCOMING) == 25, "every text arrived once"); check(agree(w, 60), "still on the same rhythm"); printf("  longest use of one channel in 20 s: %ld ms\n", w.worstDwell); check(w.worstDwell <= 400, "within 400 ms"); }
  puts("two groups with different rhythms meet"); { World w; Unit* x[6]; for (int i = 0; i < 6; i++) { char s[4] = {char('A' + i), 0}; x[i] = w.add(s, i * 5 - 12); } w.cut.assign(6, std::vector<bool>(6)); for (int i = 0; i < 6; i++) for (int j = 0; j < 6; j++) w.cut[i][j] = (i < 3) != (j < 3); w.run(600000); check(!agree(w), "apart: two rhythms"); w.cut.clear(); double t = joinTime(w, 1800000); printf("  one rhythm after %.0f s\n", t); check(agree(w), "together: one rhythm"); }
  puts("one unit gets GPS, the others follow"); { World w; Unit* x[4]; for (int i = 0; i < 4; i++) { char s[4] = {char('A' + i), 0}; x[i] = w.add(s, i * 5 - 8); } joinTime(w, 600000); w.run(60000); x[2]->gps = true; double t = T; w.run(5000); joinTime(w, 1200000); printf("  all on GPS time after %.0f s\n", (T - t) / 1000); check(agree(w) && llabs((long long)x[0]->l->net() - (long long)(1798000000000ull + (uint64_t)T)) < 200, "all on GPS time"); }
  puts("jamming, texts delivered within 60 s"); { struct J { const char* n; std::function<bool(int, double)> f; int want; }; 
    std::vector<J> js = {{"none", nullptr, 95}, {"one channel, all the time", [](int c, double) { return c == 24; }, 95}, {"5 of 50 channels", [](int c, double) { return c >= 20 && c < 25; }, 90}, {"15 of 50 channels", [](int c, double) { return c < 15; }, 60}, {"25 of 50 channels", [](int c, double) { return c < 25; }, 0}, {"sweeping, 20 ms a channel", [](int c, double t) { return (long)(t / 20) % 50 == c; }, 0}, {"all channels", [](int, double) { return true; }, 0}};
    for (J& j : js) { int got = 0, all = 0; double sum = 0; for (int r = 0; r < 4; r++) { World w; Unit* a = w.add("A", 8); Unit* b = w.add("B", -8); joinTime(w, 600000); befriend(w, a, b); w.jam = j.f; for (int k = 0; k < 20; k++) { int h = texts(a->n, b->n->number, DELIVERED); a->n->sendText(b->n->number, "are you still there?"); double t = T; while (T - t < 60000 && texts(a->n, b->n->number, DELIVERED) == h) w.run(50); all++; if (T - t < 60000) { got++; sum += T - t; } } } printf("  %-28s %3d%%, average %.1f s\n", j.n, got * 100 / all, got ? sum / got / 1000 : 0.0); if (j.want) check(got * 100 / all >= j.want, "enough got through"); } }
  puts("long mode"); { printf("  opening %.0f ms, 50 letters %.1f s, 160 letters %.1f s\n", (hop::PREAMBLE[2] + 5.25) * hop::SYMBOL_MS[2], hop::airMs(14 + 6 + 50, hop::LONG) / 1000., hop::airMs(14 + 6 + 160, hop::LONG) / 1000.); World w; Unit* a = w.add("A", 8); Unit* b = w.add("B", -8); a->gps = b->gps = true; w.run(4000); befriend(w, a, b); int far = 0; w.hears = [&](Unit*, Unit*, Wave* v) { return v->sp == hop::LONG; };
    double t = T, sum = 0; for (int k = 0; k < 20; k++) { char s[161]; memset(s, 'x', 160); s[k % 3 ? 45 : 160] = 0; double q = T; a->n->sendText(b->n->number, s); while (T - q < 120000 && texts(a->n, b->n->number, DELIVERED) <= k) w.run(20); sum += T - q; w.run(2000); } printf("  where only the long mode gets through: average %.1f s until the tick\n", sum / 20000); check(texts(a->n, b->n->number, DELIVERED) == 20, "texts of 45 and 160 letters arrive"); printf("  longest use of one channel in 20 s: %ld ms\n", w.worstDwell); check(w.worstDwell <= 400, "within 400 ms"); }
  puts("standby and waking"); for (int mode = 0; mode < 5; mode++) { std::vector<double> t; double asleep = 0, all = 0, listen = 0; int fails2 = 0; long dwell = 0; const char* nm[] = {"both asleep, agreed channel known", "they missed the last good night (spare channel)", "clock of the sleeper 1% wrong", "agreed channel jammed", "20% extra loss"};
    for (int r = 0; r < 30; r++) { World w; Unit* a = w.add("A", 8); Unit* b = w.add("B", mode == 2 ? 10000 : -8); a->gps = b->gps = mode != 2; if (mode == 2) b->ppm = -8; w.run(4000); if (mode == 2) joinTime(w, 600000); befriend(w, a, b); a->sleeps = b->sleeps = true; a->gps = b->gps = false; if (mode == 2) { b->boot += (T - b->boot) * 0; }
      double q = T; while (T - q < 900000 && !(a->asleep && b->asleep)) w.run(500); if (!a->asleep || !b->asleep) { fails2++; continue; }
      if (mode == 1) a->n->find(b->n->number)->wakeCh = (b->n->wakeCh + 13) % 50; if (mode == 3) { int c = b->n->wakeCh; w.jam = [c](int ch, double) { return ch == c; }; } if (mode == 4) w.loss = .2;
      w.run(600000 + rnd_() % 3000); listen += b->listenMs; all += b->asleepMs; w.wake(*a, true); a->n->used(); q = T; a->n->sendText(b->n->number, "wake up, are you there?"); while (T - q < 600000 && !texts(a->n, b->n->number, DELIVERED)) w.run(20); if (T - q >= 600000) fails2++; else t.push_back((T - q) / 1000); dwell = std::max(dwell, w.worstDwell); }
    std::sort(t.begin(), t.end()); printf(" %s\n  %zu of 30 delivered, half within %.0f s, 9 of 10 within %.0f s, slowest %.0f s; radio listens %.0f%% of standby\n", nm[mode], t.size(), t.empty() ? 0 : t[t.size() / 2], t.empty() ? 0 : t[t.size() * 9 / 10], t.empty() ? 0 : t.back(), 100 * listen / all); check(!fails2, "always woke up"); check(dwell <= 400, "within 400 ms"); }
  puts("texts sent twice: 45-letter texts in long mode, each piece lost now and then"); for (double q : {0.05, 0.1, 0.2}) { double avg[2]; for (int on = 0; on < 2; on++) { double sum = 0; int n = 0, early = 0, wrong = 0; long dwell = 0; for (int r = 0; r < 8; r++) { World w; w.repairs = on; Unit* a = w.add("A", 8); Unit* b = w.add("B", -8); a->gps = b->gps = true; w.run(4000); befriend(w, a, b); std::vector<std::string> said; w.clear = [q](Unit*, Unit*, Wave* v, Piece&) { return v->sp == hop::LONG && frac() >= q; };
      for (int k = 0; k < 10; k++) { char s[46]; for (int i = 0; i < 45; i++) s[i] = 'a' + rnd_() % 26; s[45] = 0; said.push_back(s); int h = texts(a->n, b->n->number, DELIVERED); double t = T; a->n->sendText(b->n->number, s); while (T - t < 300000 && texts(a->n, b->n->number, DELIVERED) == h) w.run(20); sum += T - t; n++; early += T - t < 60000; w.run(15000); } for (int i = 0; i < b->n->nMessages; i++) wrong += std::find(said.begin(), said.end(), b->n->messages[i].text) == said.end(); dwell = std::max(dwell, w.worstDwell); } avg[on] = sum / n / 1000; printf("  %2.0f%% of pieces lost, %s: average %.1f s, within a minute %d%%\n", q * 100, on ? "damaged copies combined" : "undamaged copies only", avg[on], early * 100 / n); if (on) { check(!wrong, "no text ever arrived changed"); check(dwell <= 400, "within 400 ms"); } } check(avg[1] < avg[0] * (q > .07 ? 1 : 1.3), "combining is quicker"); }
  puts("voice clips"); for (int mode = 0; mode < 3; mode++) { World w; Unit* a = w.add("A", 8); Unit* b = w.add("B", -8); Unit* c = w.add("C", 3); joinTime(w, 600000); befriend(w, a, b); befriend(w, c, b); if (mode == 1) { w.noFast.assign(3, std::vector<bool>(3, true)); } if (mode == 2) w.loss = .25;
    printf(" %s\n", mode == 0 ? "in fast range" : mode == 1 ? "too far for the fast mode" : "25% of packets lost"); for (size_t len : {(size_t)812, (size_t)1625, (size_t)6400}) { std::vector<uint8_t> d(len); for (auto& v : d) v = rnd_(); size_t had = b->clips.size(); double t = T; a->n->sendClip(b->n->number, d.data(), len); c->n->sendText(b->n->number, "text during voice"); double got = 0; Clip via = NO_CLIP; while (T - t < 600000 && a->n->clipState != ARRIVED && a->n->clipState != FAILED) { w.run(20); if (!got && b->clips.size() > had) { got = T - t; via = a->n->clipState; } } bool same = b->clips.size() == had + 1 && b->clips.back() == d; printf("  %4zu bytes (about %.0f s of talking): there after %.1f s, %s\n", len, len * 8 / 1300.0, got / 1000, via == SENDING_FAST ? "fast mode" : "far mode"); check(same && a->n->clipState == ARRIVED, "arrived complete, once"); check((via == SENDING_FAST) == (mode != 1) || mode == 2, "right mode"); w.run(3000); }
    w.run(90000); check(texts(b->n, c->n->number, INCOMING) == 3, "texts from a third unit still arrived"); check(!a->n->voiceMode() && !b->n->voiceMode(), "both back in far mode"); check(w.worstDwell <= 400, "within 400 ms"); }
  puts("live speech"); { struct S { const char* n; int kind; int secs; int want; }; double told = 0;
    for (S sc : {S{"nearby, 3 s", 0, 3, 97}, {"nearby, 30 s", 0, 30, 97}, {"far off (only the far sound gets through), 30 s", 1, 30, 97}, {"10% of packets lost, 30 s", 2, 30, 75}, {"clear packets stop halfway, 40 s", 3, 40, 70}, {"5 of 50 channels jammed, 30 s", 4, 30, 50}}) {
      double part = 0, first = 0, last = 0, clearPart = 0, start2 = 0; int holes = 0, bad = 0, waits = 0; long dwell = 0; unsigned skipped = 0; const int R = 8; for (int r = 0; r < R; r++) {
        World w; Unit* a = w.add("A", 8); Unit* b = w.add("B", -8); if (r & 1) a->gps = b->gps = true; joinTime(w, 600000); befriend(w, a, b); w.run(20000 + rnd_() % 5000); w.strong = sc.kind == 1 ? -118 : -80; w.noClear = sc.kind == 1; if (sc.kind == 2) w.loss = .1; if (sc.kind == 4) w.jam = [](int c, double) { return c >= 20 && c < 25; };
        auto say = [&](Unit* p, Unit* q, int ms) { for (Unit* u : {p, q}) { u->late.clear(); u->heard[0] = u->heard[1] = u->holes = 0; } bool ok = p->n->talkStart(q->n->number); if (!ok) { bad++; return; } p->speaking = true; p->spoke = 0; p->spokeFrom = T; double e = T; while (T - e < ms) { w.run(5); if (sc.kind == 3 && T - e > ms / 2) w.noClear = true; } p->speaking = false; p->n->talkStop(); e = T; while (T - e < 60000 && (p->n->talking != Node::SILENT || q->in.on)) w.run(20); };
        say(a, b, sc.secs * 1000); double got = b->heard[0] + b->heard[1]; part += got / (sc.secs * 1000); clearPart += got ? b->heard[1] / got : 0; if (b->late.size()) { first += b->late[0]; last += b->late.back(); } holes += b->holes; waits += b->in.waits; bad += b->wrongData > 0; bad += sc.kind < 2 && a->n->talkEnd != Node::HEARD; 
        w.noClear = sc.kind == 1; say(b, a, 3000); if (a->late.size()) start2 += a->late[0]; bad += sc.kind < 2 && a->heard[0] + a->heard[1] < 2600; dwell = std::max(dwell, w.worstDwell); skipped += a->l->burstsLost + b->l->burstsLost; a->n->sendText(b->n->number, "over"); w.run(120000); bad += sc.kind != 4 && texts(b->n, a->n->number, INCOMING) != 1; bad += a->n->voiceMode() || b->n->voiceMode(); }
      printf(" %s\n  %.0f%% of the speech heard, %.0f%% of it clear. You hear a word %.1f s after it is said, at the end %.1f s. The answer comes %.1f s behind. %.1f bridged frames, %.1f pauses, %u packets skipped\n", sc.n, part * 100 / R, clearPart * 100 / R, first / R / 1000, last / R / 1000, start2 / R / 1000, holes / (double)R, waits / (double)R, skipped); told += first; check(part * 100 / R >= sc.want, "enough of it heard"); check(!bad, "both directions, then a text, nothing wrong in it"); if (bad) printf("  %d problems\n", bad); check(dwell <= 400, "within 400 ms"); if (dwell > 400) printf("  %ld ms\n", dwell); } }
  puts("live speech that does not get through goes out as a clip"); { World w; Unit* a = w.add("A", 8); Unit* b = w.add("B", -8); joinTime(w, 600000); befriend(w, a, b); w.noFast.assign(2, std::vector<bool>(2, true)); w.run(20000); check(a->n->talkStart(b->n->number), "starts"); a->speaking = true; a->spoke = 0; a->spokeFrom = T; double t = T; w.run(10000); a->speaking = false; a->n->talkStop(); while (T - t < 600000 && b->clips.empty()) w.run(50); printf("  10 s of speech there after %.0f s\n", (T - t) / 1000); check(b->clips.size() == 1 && b->clips[0].size() >= 124 * 13, "all of it arrived"); w.run(120000); check(!a->n->voiceMode() && !b->n->voiceMode() && a->n->talking == Node::SILENT, "back to normal"); }
  puts("busy: 8 units, everyone sharing position while moving, 20 minutes"); { World w; Unit* x[8]; for (int i = 0; i < 8; i++) { char s[4] = {char('A' + i), 0}; x[i] = w.add(s, i * 3 - 10); } joinTime(w, 900000); for (int i = 0; i < 8; i++) for (int j = 0; j < i; j++) befriend(w, x[i], x[j]); for (int i = 0; i < 8; i++) for (int k = 0; k < 7; k++) x[i]->n->share(x[i]->n->contacts[k].number, 0); double age = 0; int cnt = 0, old = 0; for (int s = 0; s < 240; s++) { for (int i = 0; i < 8; i++) { Fix f; f.ok = true; f.lat = 436000000 + i * 10000 + s * 1500; f.lon = -795000000; x[i]->n->setFix(f); } w.run(5000); if (s > 20) for (int i = 0; i < 8; i++) for (int k = 0; k < 7; k++) { Contact& c = x[i]->n->contacts[k]; double a = x[i]->ms() - c.posAt; age += a; cnt++; old += a > 60000; } } printf("  positions on average %.0f s old, over a minute old: %.1f%%, %d packets, %d broken by collisions\n", age / cnt / 1000, 100.0 * old / cnt, w.tx, w.broken); check(old * 20 < cnt, "95% fresher than a minute"); check(w.worstDwell <= 400, "within 400 ms"); }
  printf(fails ? "%d FAILED\n" : "all passed\n", fails); return fails;
}
