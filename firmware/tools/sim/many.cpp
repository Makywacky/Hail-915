#define main hop_main
#include "test/hop_test.cpp"
#undef main
#include <map>
int main(int c, char** v) { int from = atoi(v[1]), n = atoi(v[2]); int sent = 0, lost = 0, dbl = 0, notick = 0, late = 0; std::vector<double> ticks;
 for (int s = from; s < from + n; s++) { seed_ = s * 7919 + 1; World w; Unit* x[4]; for (int i = 0; i < 4; i++) { char q[4] = {char('A' + i), 0}; x[i] = w.add(q, i * 13 - 20); } joinTime(w, 600000); for (int i = 0; i < 4; i++) for (int j = 0; j < i; j++) befriend(w, x[i], x[j]); w.run(5000); w.loss = .3;
  std::map<std::string, int> want; int k0 = 0; struct S { int a, b; std::string t; double at; bool tick; }; std::vector<S> all;
  for (int k = 0; k < 40; k++) { int a = rnd_() & 3, b = (a + 1 + rnd_() % 3) & 3; char t[40]; snprintf(t, 40, "text %d", k); if (x[a]->n->sendText(x[b]->n->number, t)) all.push_back({a, b, t, T, false}); double e = T + 10000 + rnd_() % 20000; while (T < e) { w.run(200); for (S& q : all) if (!q.tick) for (int i = 0; i < x[q.a]->n->nMessages; i++) { Message& m = x[q.a]->n->messages[i]; if (m.state == DELIVERED && q.t == m.text) { q.tick = true; ticks.push_back(T - q.at); } } } }
  w.run(1200000); for (S& q : all) { int got = 0, tick = 0; for (int i = 0; i < x[q.b]->n->nMessages; i++) { Message& m = x[q.b]->n->messages[i]; got += m.state == INCOMING && q.t == m.text; } for (int i = 0; i < x[q.a]->n->nMessages; i++) { Message& m = x[q.a]->n->messages[i]; tick += m.state == DELIVERED && q.t == m.text; } sent++; lost += !got; dbl += got > 1; notick += !tick; if (!got || got > 1 || !tick) printf("s%d %s %d>%d got %d tick %d\n", s, q.t.c_str(), q.a, q.b, got, tick); } }
 std::sort(ticks.begin(), ticks.end()); double sum = 0; for (double t : ticks) sum += t; printf("sent %d lost %d double %d notick %d avg %.1f p50 %.1f p90 %.1f p99 %.1f\n", sent, lost, dbl, notick, sum / ticks.size() / 1000, ticks[ticks.size() / 2] / 1000, ticks[ticks.size() * 9 / 10] / 1000, ticks[ticks.size() * 99 / 100] / 1000); }
