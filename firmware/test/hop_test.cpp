// Real hopping code plus real messaging code on a simulated band: 50 channels, two speeds, clock errors, collisions, range and jammers.
#include "../hail915/src/core/link.h"
#include "../hail915/src/core/node.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <vector>
#include <functional>
#include <algorithm>
using namespace msg; using hop::Link; using hop::Speed;
static double T = 0; static uint32_t seed_ = 11; static uint32_t rnd_() { seed_ ^= seed_ << 13; seed_ ^= seed_ >> 17; seed_ ^= seed_ << 5; return seed_; } static double frac() { return rnd_() / 4294967296.0; }
struct Unit; struct Piece { double a, b; int ch; };
struct Wave { Unit* from; double a, b; Speed sp; std::vector<Piece> p; std::vector<uint8_t> d; double header; };
struct World; 
struct Unit : Hal, hop::Phy {
  World* w; int id; double ppm = 0, boot = 0; bool on = true; Node* n; Link* l; std::vector<uint8_t> disk; int ch = 0; Speed sp = hop::FAR; Wave* rx = nullptr; Wave* tx = nullptr; double txDone = 0; std::vector<std::vector<uint8_t>> clips; bool fixed = false; double gpsErr = 0; bool gps = false; uint32_t nextTick = 0;
  uint32_t local() { return (uint32_t)((T - boot) * (1 + ppm * 1e-6)); }
  uint32_t ms() override { return local(); } uint32_t rnd() override { return rnd_(); } uint32_t epoch() override { return 1798000000u; }
  void clip(uint32_t, const uint8_t* p, size_t k) override { clips.emplace_back(p, p + k); }
  void listen(int c, Speed s) override { rx = nullptr; ch = c; sp = s; } void send(int c, Speed s, const uint8_t* p, size_t n) override; int hearing() override;
};
struct World {
  std::vector<Unit*> u; std::vector<Wave*> air; std::vector<std::vector<bool>> cut, noFast; double loss = 0; std::function<bool(int, double)> jam; long worstDwell = 0; std::vector<std::vector<Piece>> log; int tx = 0, rxok = 0, broken = 0, jammed = 0;
  Unit* add(const char* name, double ppm = 0) { Unit* x = new Unit; x->w = this; x->id = u.size(); x->ppm = ppm; x->boot = T; x->l = new Link(*x); x->l->begin(x->local()); x->n = new Node(*x); x->n->begin(100 + x->id); x->n->setName(name); u.push_back(x); log.push_back({}); return x; }
  bool link(Unit* a, Unit* b, Speed s) { if (!a->on || !b->on) return false; if (cut.size() && cut[a->id][b->id]) return false; return !(s == hop::FAST && noFast.size() && noFast[a->id][b->id]); }
  void run(double ms) {
    for (double e = T + ms; T < e; T += 1) for (size_t i = 0; i < u.size(); i++) {
      Unit& x = *u[i]; if (!x.on) continue; uint32_t t = x.local();
      if (x.tx) { if (T >= x.tx->b) { finish(x.tx); x.tx = nullptr; x.l->sent(t); } continue; }
      if (!x.rx) for (Wave* v : air) if (v->from != &x && v->sp == x.sp && v->p[0].ch == x.ch && T >= v->a && T < v->a + 6 * (1 << hop::SF[v->sp]) / 250.0 && link(v->from, &x, v->sp)) { x.rx = v; break; }
      if ((t & 1) == 0) { x.l->tick(t); }
      if (x.gps && (long)T % 1000 == (i * 37) % 1000) x.l->gpsTime(t, 1798000000000ull + (uint64_t)(T + x.gpsErr));
      if ((long)T % 5 == 0) { x.n->loop(); x.l->voice(x.n->voiceMode(), x.n->voiceShared()); if (x.l->wantsPacket()) { uint8_t b[256]; if (size_t k = x.n->nextPacket(b)) { if (k > (size_t)MAX_PACKET) { puts("TOO LONG"); exit(1); } x.l->offer(b, k, x.n->fastPacket ? hop::FAST : hop::FAR); } } }
    }
  }
  void finish(Wave* v) {
    for (Unit* x : u) if (x->rx == v) {
      bool ok = frac() >= loss, j = false; if (jam) for (Piece& p : v->p) for (double t = p.a; t < p.b; t += 20) if (jam(p.ch, t)) { j = true; break; }
      if (ok && !j) for (Wave* o : air) if (o != v && link(o->from, x, o->sp)) for (Piece& p : v->p) for (Piece& q : o->p) if (p.ch == q.ch && p.a < q.b && q.a < p.b && o->sp == v->sp) ok = false;
      if (j) { jammed++; x->rx = nullptr; x->l->broken(x->local()); continue; } if (!ok) { broken++; x->rx = nullptr; x->l->broken(x->local()); continue; }
      x->rx = nullptr; uint8_t b[256]; memcpy(b, v->d.data(), v->d.size()); size_t k = x->l->received(x->local(), b, v->d.size()); if (k) { rxok++; x->n->received(b, k, -95); }
    }
    std::vector<Wave*> keep; for (Wave* o : air) if (o->b > T - 2500 ) keep.push_back(o); air = keep; 
  }
};
void Unit::send(int c, Speed s, const uint8_t* p, size_t n) {
  Wave* v = new Wave; v->from = this; v->sp = s; v->a = T; double sym = (1 << hop::SF[s]) / 250.0, end = T + (12.25 + hop::symbols(n, s)) * sym, t = T; int k = 0; v->header = T + 20.25 * sym;
  while (t < end) { double d = k ? hop::HOP_SYMBOLS[s] * sym : (20.25 + hop::HOP_SYMBOLS[s]) * sym; v->p.push_back({t, std::min(end, t + d), k ? l->hopChannel(k) : c}); t += d; k++; }
  v->b = end; v->d.assign(p, p + n); w->air.push_back(v); rx = nullptr; tx = v; w->tx++;
  auto& g = w->log[id]; for (Piece& q : v->p) { g.push_back(q); double sum = 0; for (size_t i = g.size(); i-- && g[i].b > q.b - 20000;) if (g[i].ch == q.ch) sum += g[i].b - std::max(g[i].a, q.b - 20000); w->worstDwell = std::max(w->worstDwell, (long)ceil(sum)); }
}
int Unit::hearing() { return rx ? T > rx->header ? 2 : 1 : 0; }
static int fails = 0; 
static void check(bool c, const char* s) { printf("  %s  %s\n", c ? "ok  " : "FAIL", s); fails += !c; }
static int texts(Node* n, uint32_t from, Sent s) { int k = 0; for (int i = 0; i < n->nMessages; i++) k += n->messages[i].number == from && n->messages[i].state == s; return k; }
static bool agree(World& w, double tol = 120) { double lo = 1e18, hi = -1e18; for (Unit* x : w.u) { x->l->tick(x->local()); double v = (double)x->l->net() - T; lo = std::min(lo, v); hi = std::max(hi, v); } return hi - lo < tol; }
static double joinTime(World& w, double max) { double t = T; while (T - t < max && !agree(w)) w.run(500); return (T - t) / 1000; }
static void befriend(World& w, Unit* a, Unit* b) { a->n->add(b->n->number); double t = T; while (T - t < 300000 && !(b->n->find(a->n->number))) w.run(500); b->n->accept(a->n->number); while (T - t < 400000 && a->n->find(b->n->number)->state != FRIENDS) w.run(500); }
int main() {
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
  puts("voice clips"); for (int mode = 0; mode < 3; mode++) { World w; Unit* a = w.add("A", 8); Unit* b = w.add("B", -8); Unit* c = w.add("C", 3); joinTime(w, 600000); befriend(w, a, b); befriend(w, c, b); if (mode == 1) { w.noFast.assign(3, std::vector<bool>(3, true)); } if (mode == 2) w.loss = .25;
    printf(" %s\n", mode == 0 ? "in fast range" : mode == 1 ? "too far for the fast mode" : "25% of packets lost"); for (size_t len : {(size_t)812, (size_t)1625, (size_t)6400}) { std::vector<uint8_t> d(len); for (auto& v : d) v = rnd_(); size_t had = b->clips.size(); double t = T; a->n->sendClip(b->n->number, d.data(), len); c->n->sendText(b->n->number, "text during voice"); double got = 0; Clip via = NO_CLIP; while (T - t < 600000 && a->n->clipState != ARRIVED && a->n->clipState != FAILED) { w.run(20); if (!got && b->clips.size() > had) { got = T - t; via = a->n->clipState; } } bool same = b->clips.size() == had + 1 && b->clips.back() == d; printf("  %4zu bytes (about %.0f s of talking): there after %.1f s, %s\n", len, len * 8 / 1300.0, got / 1000, via == SENDING_FAST ? "fast mode" : "far mode"); check(same && a->n->clipState == ARRIVED, "arrived complete, once"); check((via == SENDING_FAST) == (mode != 1) || mode == 2, "right mode"); w.run(3000); }
    w.run(90000); check(texts(b->n, c->n->number, INCOMING) == 3, "texts from a third unit still arrived"); check(!a->n->voiceMode() && !b->n->voiceMode(), "both back in far mode"); check(w.worstDwell <= 400, "within 400 ms"); }
  puts("busy: 8 units, everyone sharing position while moving, 20 minutes"); { World w; Unit* x[8]; for (int i = 0; i < 8; i++) { char s[4] = {char('A' + i), 0}; x[i] = w.add(s, i * 3 - 10); } joinTime(w, 900000); for (int i = 0; i < 8; i++) for (int j = 0; j < i; j++) befriend(w, x[i], x[j]); for (int i = 0; i < 8; i++) for (int k = 0; k < 7; k++) x[i]->n->share(x[i]->n->contacts[k].number, 0); double age = 0; int cnt = 0, old = 0; for (int s = 0; s < 240; s++) { for (int i = 0; i < 8; i++) { Fix f; f.ok = true; f.lat = 436000000 + i * 10000 + s * 1500; f.lon = -795000000; x[i]->n->setFix(f); } w.run(5000); if (s > 20) for (int i = 0; i < 8; i++) for (int k = 0; k < 7; k++) { Contact& c = x[i]->n->contacts[k]; double a = x[i]->ms() - c.posAt; age += a; cnt++; old += a > 60000; } } printf("  positions on average %.0f s old, over a minute old: %.1f%%, %d packets, %d broken by collisions\n", age / cnt / 1000, 100.0 * old / cnt, w.tx, w.broken); check(old * 20 < cnt, "95% fresher than a minute"); check(w.worstDwell <= 400, "within 400 ms"); }
  printf(fails ? "%d FAILED\n" : "all passed\n", fails); return fails;
}
