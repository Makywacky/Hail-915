#define main hop_main
#include "test/hop_test.cpp"
#undef main
// a quiet evening: N friends awake, no GPS time, somebody writes now and then. How fast is the tick?
int main(int c, char** v) { int from = atoi(v[1]), n = atoi(v[2]); std::vector<double> t1; int miss = 0; for (int s = from; s < from + n; s++) { seed_ = s * 7919 + 1; World w; int N = 2 + s % 3; Unit* x[4]; for (int i = 0; i < N; i++) { char q[4] = {char('A' + i), 0}; x[i] = w.add(q, i * 13 - 20); } joinTime(w, 600000); for (int i = 0; i < N; i++) for (int j = 0; j < i; j++) befriend(w, x[i], x[j]);
 for (int k = 0; k < 15; k++) { w.run(20000 + rnd_() % 160000); int a = rnd_() % N, b = (a + 1 + rnd_() % (N - 1)) % N; int h = texts(x[a]->n, x[b]->n->number, DELIVERED); if (!x[a]->n->sendText(x[b]->n->number, "are you still there?")) continue; double t = T; while (T - t < 300000 && texts(x[a]->n, x[b]->n->number, DELIVERED) == h) w.run(50); if (T - t >= 300000) miss++; t1.push_back((T - t) / 1000); } }
 for (double t : t1) printf("%.2f\n", t); }
