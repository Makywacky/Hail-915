
#define main hop_main
#include "/home/user/hail-915/firmware/test/hop_test.cpp"
#undef main
// restart: off for D ms, clock wrong by up to 1%
int main(int c, char** v) { int from = atoi(v[1]), n = atoi(v[2]); for (int D : {2000}) for (int s = from; s < from + n; s++) { seed_ = s * 7919 + 1; World w; Unit* a = w.add("A", 8); Unit* b = w.add("B", -8); joinTime(w, 600000); befriend(w, a, b);
 for (int k = 0; k < 3; k++) { w.run(20000 + rnd_() % 60000); Unit* u = rnd_() & 1 ? a : b; Link* old = u->l; u->rx = nullptr; if (u->tx) { w.run(8000); } int64_t net = old->net(); u->on = false; w.run(D); u->on = true; u->l = new Link(*u); u->l->begin(u->local());
#ifdef RES
 u->l->resume(u->local(), net + D + (int64_t)((frac() * 2 - 1) * .01 * D), D);
#endif
 u->fixSeen = 0; u->metSeen = 0; w.run(rnd_() % 10000); Unit *p = rnd_() & 1 ? a : b, *q = p == a ? b : a; unsigned m0=a->l->meets+b->l->meets, pr=u->l->probes; double met=0; int h = texts(p->n, q->n->number, DELIVERED); if (!p->n->sendText(q->n->number, "back")) continue; double t = T; while (T - t < 900000 && texts(p->n, q->n->number, DELIVERED) == h) { w.run(50); { long long o=(long long)(a->l->net()-b->l->net()); if (!met && o<400 && o>-400) met=T-t; } } printf("met %.1f done %.1f probes %u sender %s msgs %d off %lld\n",met/1000,(T-t)/1000,u->l->probes-pr,p==u?"restarted":"other",0,(long long)((a->l->net()-b->l->net()))); } } }
