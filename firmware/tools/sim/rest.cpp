#define main hop_main
#include "test/hop_test.cpp"
#undef main
int main(int c, char** v) { int from = atoi(v[1]), n = atoi(v[2]); for (int s = from; s < from + n; s++) { seed_ = s * 7919 + 1; World w; Unit* a = w.add("A", 8); Unit* b = w.add("B", -8); joinTime(w, 600000); befriend(w, a, b);
 for (int k = 0; k < 6; k++) { w.run(20000 + rnd_() % 200000); Unit* u = rnd_() & 1 ? a : b; Link* old = u->l; u->rx = nullptr; if (u->tx) { w.run(8000); } u->l = new Link(*u); u->l->begin(u->local()); u->fixSeen = 0; u->metSeen = 0; w.run(rnd_() % 10000); Unit *p = rnd_() & 1 ? a : b, *q = p == a ? b : a; int h = texts(p->n, q->n->number, DELIVERED); if (!p->n->sendText(q->n->number, "back")) continue; double t = T; while (T - t < 900000 && texts(p->n, q->n->number, DELIVERED) == h) w.run(50); printf("%.1f\n", (T - t) / 1000); } } }
