// Days in the life of four Hails on the radio simulator: walking in and out of range, sleeping, restarting, texting at random. Every text must arrive once, unchanged, and get its tick.
// g++ -std=c++17 -O2 test/soak_test.cpp hail915/src/core/{node,seal,secret,link}.cpp -o s && ./s [random number] [hours]
#define main hop_main
#include "hop_test.cpp"
#undef main
struct Text { int from, to; std::string s; double at; };
int main(int argc, char** argv) {
  if (argc > 1) seed_ = atoi(argv[1]) * 7919 + 1; int hours = argc > 2 ? atoi(argv[2]) : 12; const int N = 4; World w; Unit* x[N]; for (int i = 0; i < N; i++) { char s[4] = {char('A' + i), 0}; x[i] = w.add(s, i * 13 - 20); }
  w.cut.assign(N, std::vector<bool>(N)); joinTime(w, 600000); for (int i = 0; i < N; i++) for (int j = 0; j < i; j++) befriend(w, x[i], x[j]); w.run(60000); for (Unit* u : x) u->sleeps = true;
  std::vector<Text> said; int restarts = 0, wokeUps = 0; double all = hours * 3600000.0, t0 = T, next = T, move = T;
  // half of the restarts are power cuts, without time to save
  double off[N] = {0}; auto restart = [&](Unit* u) { if (rnd_() & 1) u->n->flush(); restarts++; Node* old = u->n; u->n = new Node(*u); u->n->begin(100 + u->id); delete old; int64_t net = u->l->net(); delete u->l; u->l = new Link(*u); u->l->begin(u->local()); if (int r = rnd_() % 3) u->l->resume(u->local(), net + 25000 + (r == 1 ? rnd_() % 500 - 250.0 : rnd_() % 60000 - 30000.0), 25000);      // one in three with a clock that is far off
  u->fixSeen = 0; u->rx = nullptr; u->bw = nullptr; u->asleep = false; u->stage = 0; u->on = false; off[u->id] = T + 25000; };
  while (T - t0 < all) {
    w.run(5000); for (Unit* u : x) if (!u->on && T > off[u->id]) u->on = true;
    if (T > move) { move = T + 300000 + rnd_() % 1800000; for (int i = 0; i < N; i++) for (int j = 0; j < i; j++) w.cut[i][j] = w.cut[j][i] = rnd_() % 4 == 0; w.loss = rnd_() % 3 ? 0 : .15; int c = rnd_() % 50; if (rnd_() % 3 == 0) w.jam = [c](int ch, double) { return ch >= c && ch < c + 4; }; else w.jam = nullptr; int g = rnd_() % (N + 2); for (int i = 0; i < N; i++) x[i]->gps = i == g; }
    if (T > next && T - t0 < all - 3 * 3600000.0) { next = T + (rnd_() % 3 ? 20000 + rnd_() % 200000 : rnd_() % 2400000); int a = rnd_() % N, b = (a + 1 + rnd_() % (N - 1)) % N; if (!x[a]->on || x[a]->tx || x[a]->asleep && x[a]->stage > 1) continue; if (x[a]->asleep) { w.wake(*x[a], true); wokeUps++; } x[a]->n->used(); char s[100]; snprintf(s, 100, "%c to %c, number %zu, %0*d", 'A' + a, 'A' + b, said.size(), 1 + (int)(rnd_() % 60), 7); if (x[a]->n->sendText(x[b]->n->number, s)) said.push_back({a, b, s, T}); }
    if (rnd_() % 1500 == 0) { Unit* u = x[rnd_() % N]; if (u->on && !u->tx && !u->bw && !u->rx) restart(u); }
    if (T - t0 > all - 3 * 3600000.0) { for (auto& r : w.cut) std::fill(r.begin(), r.end(), false); w.loss = 0; w.jam = nullptr; }       // the last three hours everyone is together
  }
  int missing = 0, twice = 0, noTick = 0, out = 0; for (Text& q : said) { int k = 0, tick = 0, there = 0; for (int i = 0; i < x[q.to]->n->nMessages; i++) k += x[q.to]->n->messages[i].text == q.s && x[q.to]->n->messages[i].state == INCOMING; for (int i = 0; i < x[q.from]->n->nMessages; i++) if (x[q.from]->n->messages[i].text == q.s) { there++; tick += x[q.from]->n->messages[i].state == DELIVERED; } if (!there) { out++; continue; } if (!k && tick && x[q.to]->n->nMessages == MAX_MESSAGES) { double kept = 1e18; for (Text& o : said) for (int i = 0; i < MAX_MESSAGES; i++) if (o.at < kept && o.s == x[q.to]->n->messages[i].text) kept = o.at; if (kept > q.at) { out++; continue; } }      // it arrived, and the memory of the other one has been filled up since
    missing += !k; twice += k > 1; noTick += k && !tick; if (!k) printf("  missing: %s, said after %.1f h\n", q.s.c_str(), (q.at - t0) / 3600000); }
  int wrong = 0; for (Unit* u : x) for (int i = 0; i < u->n->nMessages; i++) if (u->n->messages[i].state == INCOMING) { bool ok = false; for (Text& q : said) ok |= q.s == u->n->messages[i].text && x[q.to] == u && x[q.from]->n->number == u->n->messages[i].number; wrong += !ok; }
  printf("%zu texts in %d h, %d restarts, %d wake-ups, %d older than the memory\n", said.size(), hours, restarts, wokeUps, out); check(!missing, "every text arrived"); check(!twice, "none twice"); check(!wrong, "none changed or from the wrong person"); check(!noTick, "all ticked"); check(w.worstDwell <= 400, "within 400 ms"); printf(fails ? "%d FAILED\n" : "all passed\n", fails); return fails;
}
