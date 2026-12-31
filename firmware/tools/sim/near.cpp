#define main hop_main
#include "test/hop_test.cpp"
#undef main
// near <seed> <units> <seconds between texts of everybody together>: friends close by, texts at random moments
int main(int c, char** v) { seed_ = atoi(v[1]) * 7919 + 1; int n = atoi(v[2]); double every = atof(v[3]) * 1000; World w; std::vector<Unit*> u; const char* N[] = {"A","B","C","D","E","F","G","H"}; for (int i = 0; i < n; i++) { u.push_back(w.add(N[i], i * 5 - 8)); u[i]->gps = !getenv("NOGPS"); } w.run(4000); for (int i = 0; i < n; i++) for (int j = i + 1; j < n; j++) { befriend(w, u[i], u[j]); w.run(2000); } w.run(20000);
  struct M { Unit *x, *y; std::string s; double t, got = 0; int base; }; std::vector<M> m; double next = T; int sent = 0, total = 60;
  auto acked = [&](M& k) { for (int i = 0; i < k.x->n->nMessages; i++) { Message& q = k.x->n->messages[i]; if (q.state == DELIVERED && k.s == q.text) return true; } return false; };
  while (sent < total || !m.empty()) { if (sent < total && T >= next) { next = T - every * log(1 - frac()); int a = rnd_() % n, b = (a + 1 + rnd_() % (n - 1)) % n; char s[80]; int l = 5 + rnd_() % 50; for (int i = 0; i < l; i++) s[i] = 'a' + rnd_() % 26; s[l] = 0; u[a]->n->sendText(u[b]->n->number, s); m.push_back({u[a], u[b], s, T}); sent++; }
    w.run(20); for (size_t i = 0; i < m.size(); i++) { M& k = m[i]; if (!k.got && came(k.y->n, k.s.c_str())) k.got = T - k.t; if (acked(k) || T - k.t > 200000) { printf("G %.2f %.2f\n", (k.got ? k.got : 200000) / 1000, (T - k.t) / 1000); m.erase(m.begin() + i--); } } } }
