// The mesh on the full radio simulator of hop_test.cpp: every piece of every packet, collisions, clocks, the 0.4 s limit.
// g++ -std=c++17 -O2 test/mesh_test.cpp hail915/src/core/{node,seal,secret,link}.cpp -o m && ./m [random number]
#define main hop_main
#include "test/hop_test.cpp"
#undef main
static int exact(Node* n, const char* s) { int k = 0; for (int i = 0; i < n->nMessages; i++) k += n->messages[i].state == INCOMING && !strcmp(n->messages[i].text, s); return k; }
static void line(World& w, int n, int reach = 1) { for (int i = 0; i < n; i++) { char s[4] = {char('A' + i), 0}; Unit* x = w.add(s, i * 5 - 10); x->gps = true; x->gpsErr = i * 13 % 60 - 30; } w.cut.assign(n, std::vector<bool>(n)); for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) w.cut[i][j] = abs(i - j) > reach; }
static bool friends(World& w, Unit* a, Unit* b, double max) { a->n->add(b->n->number); double t = T; while (T - t < max) { w.run(500); Contact* c = b->n->find(a->n->number); if (c && c->state == ASKS_ME) b->n->accept(a->n->number); Contact* d = a->n->find(b->n->number); if (c && c->state == FRIENDS && d && d->state == FRIENDS) return true; } return false; }
struct Got { int sent = 0, got = 0, tick = 0; std::vector<double> t, k; void show(const char* s) { std::sort(t.begin(), t.end()); std::sort(k.begin(), k.end()); printf("  %-34s %3d%% arrived, half within %3.0f s, 9 of 10 within %3.0f s; %3d%% ticked, half within %3.0f s\n", s, got * 100 / std::max(1, sent), t.size() ? t[t.size() / 2] : 0, t.size() ? t[t.size() * 9 / 10] : 0, tick * 100 / std::max(1, sent), k.size() ? k[k.size() / 2] : 0); fflush(stdout); } };
static void text(World& w, Unit* a, Unit* b, Got& g, double max = 240000, double rest = 20000) {
  static int nr = 0; char s[60]; snprintf(s, 60, "deer heading your way, north ridge %d", ++nr); int d = texts(a->n, b->n->number, DELIVERED); double t = T, in = 0; g.sent++; if (!a->n->sendText(b->n->number, s)) return;
  while (T - t < max && texts(a->n, b->n->number, DELIVERED) == d) { w.run(50); if (!in && exact(b->n, s)) { in = T - t; } } if (!in && exact(b->n, s)) in = T - t;
  if (in) { g.got++; g.t.push_back(in / 1000); } if (texts(a->n, b->n->number, DELIVERED) > d) { g.tick++; g.k.push_back((T - t) / 1000); } w.run(rest); if (exact(b->n, s) > 1) check(false, "never twice");
}
int main(int argc, char** argv) {
  if (argc > 1) seed_ = atoi(argv[1]); bool trace = argc > 2;
  puts("hunting group in forest, 1 W, whips. Everyone walks around in a square, shares their position with all, and texts now and then");
  for (int n : {5, 8}) for (double side : {2.5, 4.0, 5.5}) { Got g[2]; double seen[2] = {0, 0}, age[2] = {0, 0}; int cnt[2] = {0, 0}; long dwell = 0; for (int r = 0; r < 2; r++) for (int on = ON; on < ON + 1; on++) {
      uint32_t keep = seed_; World w; std::vector<double> X(n), Y(n), sh(n * n); for (int i = 0; i < n; i++) { char s[4] = {char('A' + i), 0}; Unit* u = w.add(s, i * 4 - 10); u->gps = true; u->n->relay = on; }
      w.run(8000); for (int i = 0; i < n; i++) for (int j = i + 1; j < n; j++) { Node::befriend_(*w.u[i]->n, *w.u[j]->n); }
      uint32_t s2 = 1000 + (r + 2 * (argc > 1 ? atoi(argv[1]) : 0)) * 77 + n; auto rr = [&] { s2 = s2 * 1664525u + 1013904223u; return (s2 >> 8) / 16777216.0; }; for (int i = 0; i < n; i++) { X[i] = rr() * side; Y[i] = rr() * side; for (int j = 0; j < i; j++) sh[i * n + j] = sh[j * n + i] = 6 * sqrt(-2 * log(rr() + 1e-9)) * cos(6.2832 * rr()); }
      double fadeAt[8][8] = {{0}}, fade[8][8]; for (auto& q : fade) for (double& v : q) v = 0;
      w.clear = [&](Unit* a, Unit* b, Wave* v, Piece&) { int i = a->id, j = b->id; double d = std::max(.02, hypot(X[i] - X[j], Y[i] - Y[j])), A = 30.4, loss = 32.44 + 20 * log10(915) + 20 * log10(d); double two = 40 * log10(d * 1000) - 20 * log10(1.5 * 1.5); loss = std::max(loss, two) + A * (1 - exp(-d * 100 / A)); double f = -10 * log10(-log(1 - frac()) + 1e-6); return 30 + 4 - 4 - loss - sh[i * n + j] - f >= (v->sp == hop::LONG ? -136 : -130.5); };
      for (int i = 0; i < n; i++) { Fix f; f.ok = true; f.lat = 440000000 + Y[i] * 90000; f.lon = -790000000 + X[i] * 125000; w.u[i]->n->setFix(f); for (int j = 0; j < n; j++) if (i != j) w.u[i]->n->share(w.u[j]->n->number, 0); } std::vector<double> dir(n), ax = X, ay = Y; uint32_t s3 = s2; auto r3 = [&] { s3 = s3 * 1664525u + 1013904223u; return (s3 >> 8) / 16777216.0; }; for (double& q : dir) q = r3() * 6.2832; each = [&] { for (int i = 0; i < n; i++) { if (r3() < .01) dir[i] += r3() * 3 - 1.5; double x = X[i] + cos(dir[i]) * .001, y = Y[i] + sin(dir[i]) * .001; if (x < 0 || y < 0 || x > side || y > side) dir[i] += 2; else { X[i] = x; Y[i] = y; } Fix f; f.ok = true; f.lat = 440000000 + Y[i] * 90000; f.lon = -790000000 + X[i] * 125000; w.u[i]->n->setFix(f); } };
      w.run(300000);
      for (int k = 0; k < 12; k++) { int a = rr() * n, b = rr() * (n - 1); if (b >= a) b++; text(w, w.u[a], w.u[b], g[on], 240000, 15000); for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) if (i != j) { cnt[on]++; Contact* c = w.u[i]->n->find(w.u[j]->n->number); seen[on] += c->live; if (c->live) age[on] += (w.u[i]->n->t_() - c->posAt) / 1000.0; } }
      each = nullptr; dwell = std::max(dwell, w.worstDwell); }
    for (double q : g[ON].t) printf("T %d_%.1f %.2f\n", n, side, q); for (int q = g[ON].got; q < g[ON].sent; q++) printf("T %d_%.1f 240\n", n, side); printf("L %d_%.1f %.4f %.1f\n", n, side, seen[ON] * 100 / cnt[ON], age[ON] / std::max(1., seen[ON])); }
  return 0; }
