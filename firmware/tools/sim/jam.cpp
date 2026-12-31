#define main hop_main
#include "test/hop_test.cpp"
#undef main
int main(int c, char** v) { int from = atoi(v[1]), n = atoi(v[2]); for (int m : {15, 25}) { int got = 0, all = 0; double sum = 0; for (int s = from; s < from + n; s++) { seed_ = s * 7919 + 1; World w; Unit* a = w.add("A", 8); Unit* b = w.add("B", -8); joinTime(w, 600000); befriend(w, a, b); w.jam = [m](int c, double) { return c < m; }; for (int k = 0; k < 20; k++) { int h = texts(a->n, b->n->number, DELIVERED); a->n->sendText(b->n->number, "are you still there?"); double t = T; while (T - t < 60000 && texts(a->n, b->n->number, DELIVERED) == h) w.run(50); all++; if (T - t < 60000) { got++; sum += T - t; } } } printf("J%d %d %d %.0f\n", m, got, all, sum); } }
