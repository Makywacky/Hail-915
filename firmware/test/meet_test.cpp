// How long two Hails without a shared clock take to find each other, and then to become friends. ./x [first number] [how many]: number, GPS, seconds to join, request, accept
#define main hop_main
#include "hop_test.cpp"
#undef main
int main(int c, char** v) { int from = c > 1 ? atoi(v[1]) : 1, n = c > 2 ? atoi(v[2]) : 40; for (int s = from; s < from + n; s++) { seed_ = s * 7919 + 1; World w; Unit* a = w.add("A", 8); Unit* b = w.add("B", -8); if (s & 1) a->gps = b->gps = true; else if (s & 2) w.run(rnd_() % 60000); double j = joinTime(w, 3600000); double t = T; a->n->add(b->n->number); while (T - t < 1800000 && !b->n->find(a->n->number)) w.run(200); double f = (T - t) / 1000; b->n->accept(a->n->number); t = T; auto ok = [](Unit* x) { return x->n->nContacts && x->n->contacts[0].state == FRIENDS && x->n->contacts[0].k.ready; }; while (T - t < 1800000 && !(ok(a) && ok(b))) w.run(200); printf("%d %d %.1f %.1f %.1f\n", s, s & 1, j, f, (T - t) / 1000); } }
