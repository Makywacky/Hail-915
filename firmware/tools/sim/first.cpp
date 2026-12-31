#define main hop_main
#include "test/hop_test.cpp"
#undef main
// first <seed> <units>: just switched on, no GPS, one asks the other to be friends. Seconds until the request is there, and until both are friends
int main(int c, char** v) { seed_ = atoi(v[1]) * 7919 + 1; int n = atoi(v[2]); World w; std::vector<Unit*> u; const char* N[] = {"A","B","C","D","E"}; for (int i = 0; i < n; i++) { u.push_back(w.add(N[i], i * 5 - 8)); w.run(rnd_() % 5000); } w.run(4000);
  Unit *a = u[0], *b = u[1]; double t = T, met = 0, got = 0; a->n->add(b->n->number); auto done = [](Unit* x, Unit* y) { Contact* c = x->n->find(y->n->number); return c && c->state == FRIENDS && c->k.ready; };
  while (T - t < 1500000) { w.run(100); if (!met && llabs((long long)(a->l->net() - b->l->net())) < 200) met = T - t; if (!got && b->n->find(a->n->number)) { got = T - t; b->n->accept(a->n->number); } if (got && done(a, b) && done(b, a)) break; }
  printf("G %.1f %.1f %.1f\n", (got ? got : 1500000) / 1000, (T - t) / 1000, met / 1000); }
