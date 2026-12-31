// Thousands of short conversations by voice on the radio simulator: nearby, far, with loss, out of clear range halfway, and jammed. Counts what goes wrong.
// g++ -std=c++17 -O2 test/voice_test.cpp hail915/src/core/{node,seal,secret,link}.cpp -o v && ./v [first number] [how many]
#define main hop_main
#include "hop_test.cpp"
#undef main
int main(int c, char** v) { int from = c > 1 ? atoi(v[1]) : 1, n = c > 2 ? atoi(v[2]) : 100; int cnt[8] = {0}, runs = 0;
 for (int s = from; s < from + n; s++) for (int kind = 0; kind < 5; kind++) { seed_ = s * 7919 + kind + 1; runs++;
  World w; Unit* a = w.add("A", 8); Unit* b = w.add("B", -8); if (s & 1) a->gps = b->gps = true; joinTime(w, 600000); befriend(w, a, b);
  if (!b->n->find(a->n->number) || b->n->contacts[0].state != FRIENDS || a->n->contacts[0].state != FRIENDS || !a->n->contacts[0].k.knowsMe) { cnt[7]++; printf("s%d k%d NOFRIENDS state %d %d\n", s, kind, a->n->nContacts ? a->n->contacts[0].state : -1, b->n->nContacts ? b->n->contacts[0].state : -1); continue; }
  w.run(20000 + rnd_() % 5000); w.strong = kind == 1 ? -118 : -80; w.noClear = kind == 1; if (kind == 2) w.loss = .1; if (kind == 4) w.jam = [](int c, double) { return c >= 20 && c < 25; };
  auto say = [&](Unit* p, Unit* q, int ms) { for (Unit* u : {p, q}) { u->late.clear(); u->heard[0] = u->heard[1] = u->holes = 0; } bool ok = p->n->talkStart(q->n->number); if (!ok) return false; p->speaking = true; p->spoke = 0; p->spokeFrom = T; double e = T; while (T - e < ms) { w.run(5); if (kind == 3 && T - e > ms / 2) w.noClear = true; } p->speaking = false; p->n->talkStop(); e = T; while (T - e < 60000 && (p->n->talking != Node::SILENT || q->in.on)) w.run(20); return true; };
  std::string why; auto bad = [&](int k, const char* t) { cnt[k]++; why += t; why += "; "; };
  if (!say(a, b, 30000)) bad(0, "start refused"); if (b->wrongData) bad(1, "wrong data"); if (kind < 2 && a->n->talkEnd != Node::HEARD) bad(2, "not told heard");
  w.noClear = kind == 1; if (!say(b, a, 3000)) bad(0, "answer refused"); if (kind < 2 && a->heard[0] + a->heard[1] < 2600) { bad(3, "answer short"); char x[60]; snprintf(x, 60, "(%d ms) ", a->heard[0] + a->heard[1]); why += x; }
  a->n->sendText(b->n->number, "over"); double t = T; while (T - t < 120000) w.run(100); int got = 0; for (int i = 0; i < b->n->nMessages; i++) got += b->n->messages[i].state == INCOMING && !strcmp(b->n->messages[i].text, "over"); if (got != 1) { bad(4, "text count"); why += std::to_string(got); } if (a->n->voiceMode() || b->n->voiceMode()) bad(5, "still voice mode");
  if (w.worstDwell > 400) bad(6, "dwell");
  if (why.size()) printf("s%d k%d %s\n", s, kind, why.c_str()); }
 printf("runs %d refused %d wrong %d nothead %d short %d text %d voicemode %d dwell %d nofriends %d\n", runs, cnt[0], cnt[1], cnt[2], cnt[3], cnt[4], cnt[5], cnt[6], cnt[7]); }
