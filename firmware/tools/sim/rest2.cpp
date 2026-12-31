#define main hop_main
#include "HOPT"
#undef main
// restart: off for D ms, clock wrong by up to 1%
int main(int c, char** v) { int from = atoi(v[1]), n = atoi(v[2]); for (int D : {3000, 60000, 300000, 900000, 3600000}) for (int s = from; s < from + n; s++) { seed_ = s * 7919 + 1; World w; Unit* a = w.add("A", 8); Unit* b = w.add("B", -8); joinTime(w, 600000); befriend(w, a, b);
 for (int k = 0; k < 3; k++) { w.run(20000 + rnd_() % 60000); Unit* u = rnd_() & 1 ? a : b; Link* old = u->l; u->rx = nullptr; if (u->tx) { w.run(8000); } int64_t net = old->net(); u->on = false; w.run(D); u->on = true; u->l = new Link(*u); u->l->begin(u->local());
#ifdef RES
 u->l->resume(u->local(), net + D + (int64_t)((frac() * 2 - 1) * .01 * D), D);
#endif
 u->fixSeen = 0; u->metSeen = 0; w.run(rnd_() % 10000); Unit *p = rnd_() & 1 ? a : b, *q = p == a ? b : a; int h = texts(p->n, q->n->number, DELIVERED); if (!p->n->sendText(q->n->number, "back")) continue; double t = T; while (T - t < 900000 && texts(p->n, q->n->number, DELIVERED) == h) w.run(50); printf("%d %.1f\n", D / 1000, (T - t) / 1000); } } }
