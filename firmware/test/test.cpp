// Runs several messengers on a simulated radio channel with loss, collisions and range.
#include "../hail915/src/core/node.h"
#include <stdio.h>
#include <stdlib.h>
#include <vector>
#include <algorithm>
#include <string>
using namespace msg;
static uint32_t now_ = 1, seed_ = 7; static uint32_t rnd_() { seed_ ^= seed_ << 13; seed_ ^= seed_ >> 17; seed_ ^= seed_ << 5; return seed_; }
struct H : Hal { std::vector<uint8_t> disk; uint32_t ms() override { return now_; } uint32_t rnd() override { return rnd_(); } uint32_t epoch() override { return 1798000000u + now_ / 1000; }
  void save(const void* p, size_t n) override { disk.assign((const uint8_t*)p, (const uint8_t*)p + n); } size_t load(void* p, size_t m) override { size_t n = disk.size() < m ? disk.size() : m; if (n) memcpy(p, disk.data(), n); return n; } };
struct Air { struct U { H h; Node* n; bool on = true; uint32_t busyUntil = 0, from = 0, next = 0; std::vector<uint8_t> pkt; bool hit = false; }; std::vector<U*> u; double loss = 0; std::vector<std::vector<bool>> cut; int sent = 0, crashed = 0;
  int add(const char* name) { U* x = new U; x->n = new Node(x->h); x->n->begin(100 + u.size()); if (name) x->n->setName(name); u.push_back(x); return u.size() - 1; }
  bool link(int a, int b) { return u[a]->on && u[b]->on && !(cut.size() && cut[a][b]); }
  void run(uint32_t ms) { for (uint32_t e = now_ + ms; now_ < e; now_ += 5) for (size_t i = 0; i < u.size(); i++) { U& x = *u[i]; if (!x.on) continue; x.n->loop();
      if (x.pkt.size()) { if (now_ >= x.busyUntil) { for (size_t j = 0; j < u.size(); j++) if (j != i && link(i, j) && u[j]->pkt.empty()) { if (x.hit) { crashed++; continue; } if ((rnd_() % 10000) / 10000.0 >= loss) u[j]->n->received(x.pkt.data(), x.pkt.size(), -90); } x.pkt.clear(); x.next = now_ + 60 + rnd_() % 200; } continue; }
      if (now_ < x.next) continue; bool quiet = true; for (size_t j = 0; j < u.size(); j++) if (j != i && u[j]->pkt.size() && link(j, i) && now_ >= u[j]->from + 15) quiet = false; if (!quiet) { x.next = now_ + 40 + rnd_() % 160; continue; }
      uint8_t b[256]; size_t n = x.n->nextReply(b); if (!n) n = x.n->nextPacket(b); if (n > (size_t)MAX_PACKET) { printf("TOO LONG\n"); exit(1); } if (n) { x.pkt.assign(b, b + n); x.from = now_; x.busyUntil = now_ + 60 + n * 3; x.hit = false; sent++; for (size_t j = 0; j < u.size(); j++) if (j != i && u[j]->pkt.size()) { u[j]->hit = true; x.hit = true; } } } }
};
static int fails = 0; 
#define CHECK(c) do { if (c) printf("  ok    %s\n", #c); else { printf("  FAIL  %s (line %d)\n", #c, __LINE__); fails++; } } while (0)
static int texts(Node* n, uint32_t from, Sent s) { int k = 0; for (int i = 0; i < n->nMessages; i++) k += n->messages[i].number == from && n->messages[i].state == s; return k; }
int main() {
  for (double loss : {0.0, 0.3, 0.6}) {
    printf("four messengers, %d%% of packets lost\n", (int)(loss * 100)); Air a; a.loss = loss; Node* n[4]; const char* nm[] = {"Max", "Alex", "Sam", "Zo\xC3\xA9"}; for (int i = 0; i < 4; i++) n[i] = a.u[a.add(nm[i])]->n;
    a.run(20000); n[0]->add(n[1]->number, "Lex"); n[0]->add(n[2]->number); n[3]->add(n[0]->number); a.run(120000);
    CHECK(n[1]->find(n[0]->number) && n[1]->find(n[0]->number)->state == ASKS_ME); CHECK(!strcmp(n[1]->find(n[0]->number)->name, "Max")); CHECK(n[0]->find(n[3]->number)->state == ASKS_ME); CHECK(!n[0]->sendText(n[1]->number, "too early"));
    n[1]->accept(n[0]->number); n[2]->accept(n[0]->number); n[0]->accept(n[3]->number); a.run(300000);
    for (int i = 1; i < 4; i++) { CHECK(n[0]->find(n[i]->number)->state == FRIENDS); CHECK(n[i]->find(n[0]->number)->state == FRIENDS); }
    CHECK(!strcmp(n[0]->find(n[1]->number)->name, "Lex")); CHECK(!strcmp(n[0]->find(n[2]->number)->name, "Sam"));
    for (int k = 0; k < 10; k++) { char t[40]; snprintf(t, 40, "message %d", k); n[0]->sendText(n[1]->number, t); n[1]->sendText(n[0]->number, t); n[2]->sendText(n[0]->number, t); a.run(3000); } a.run(600000);
    CHECK(texts(n[1], n[0]->number, INCOMING) == 10); CHECK(texts(n[0], n[1]->number, INCOMING) == 10); CHECK(texts(n[0], n[2]->number, INCOMING) == 10); CHECK(texts(n[0], n[1]->number, DELIVERED) == 10);
    Fix f; f.ok = true; f.lat = 436435000; f.lon = -795655000; n[0]->setFix(f); n[0]->share(n[1]->number, 0); n[0]->share(n[3]->number, 600); for (int i = 0; i < 60 && !(n[1]->find(n[0]->number)->live && n[3]->find(n[0]->number)->live); i++) a.run(10000);
    CHECK(n[1]->find(n[0]->number)->live); CHECK(n[3]->find(n[0]->number)->live); CHECK(!n[2]->find(n[0]->number)->pos.ok); CHECK(n[1]->find(n[0]->number)->pos.lat == f.lat && n[1]->find(n[0]->number)->pos.lon == f.lon);
    for (int k = 0; k < 40; k++) { f.lat += 3000; n[0]->setFix(f); a.run(3000); } a.run(70000); if (loss < .5) CHECK(metres(n[1]->find(n[0]->number)->pos, f) < 150);
    a.run(640000); CHECK(!n[0]->find(n[3]->number)->sharing); CHECK(!n[3]->find(n[0]->number)->live); CHECK(n[0]->find(n[1]->number)->sharing);
    n[0]->remove(n[2]->number); a.run(100000); CHECK(!n[0]->find(n[2]->number)); CHECK(n[2]->find(n[0]->number)->state == NONE); CHECK(!n[2]->sendText(n[0]->number, "x"));
    printf("  packets sent %d\n", a.sent);
  }
  { printf("out of range, then back; restart keeps everything\n"); Air a; int x = a.add("A"), y = a.add("B"); Node *p = a.u[x]->n, *q = a.u[y]->n; a.run(9000); p->add(q->number); a.run(9000); q->add(p->number); a.run(20000); CHECK(p->find(q->number)->state == FRIENDS);
    a.u[y]->on = false; p->sendText(q->number, "are you there"); a.run(3600000); CHECK(texts(p, q->number, WAITING) == 1);
    Node* r = new Node(a.u[x]->h); r->begin(100); CHECK(r->number == p->number && !strcmp(r->name, "A") && r->nContacts == 1 && r->nMessages == 1); a.u[x]->n = p = r; a.u[y]->on = true; a.run(400000); CHECK(texts(p, q->number, DELIVERED) == 1); CHECK(texts(q, p->number, INCOMING) == 1); }
  { printf("both ask at once; same number twice; strangers; junk\n"); Air a; int x = a.add("A"), y = a.add("B"); Node *p = a.u[x]->n, *q = a.u[y]->n; a.run(9000); p->add(q->number); q->add(p->number); a.run(60000); CHECK(p->find(q->number)->state == FRIENDS && q->find(p->number)->state == FRIENDS);
    int z = a.add("C"); Node* c = a.u[z]->n; c->number = p->number; a.run(700000); CHECK(c->number != p->number); CHECK(!c->add(c->number)); CHECK(!c->add(0));
    for (int i = 0; i < 300000; i++) { uint8_t b[255]; size_t n = rnd_() % 255; for (size_t j = 0; j < n; j++) b[j] = rnd_(); if (rnd_() & 1 && n > 14) { b[0] = 'M'; b[1] = 'z'; b[2] = 0x20 | (b[2] & 15); if (b[3] & 1) { b[3] = p->number; b[4] = p->number >> 8; b[5] = p->number >> 16; } if (b[4] & 1) { b[6] = q->number; b[7] = q->number >> 8; b[8] = q->number >> 16; } } p->received(b, n, -100); if (i % 50 == 0) { uint8_t o[256]; p->loop(); p->nextPacket(o); } } printf("  300000 junk packets survived, contacts %d\n", p->nContacts); }
  { printf("number busy: 12 messengers all sharing with 8 friends for 30 minutes\n"); Air a; Node* n[12]; for (int i = 0; i < 12; i++) { char s[16]; snprintf(s, 16, "U%d", i); n[i] = a.u[a.add(s)]->n; } a.run(20000); for (int i = 0; i < 12; i++) for (int j = 0; j < i; j++) n[i]->add(n[j]->number); a.run(60000); for (int r = 0; r < 10; r++) { for (int i = 0; i < 12; i++) for (int k = 0; k < n[i]->nContacts; k++) n[i]->accept(n[i]->contacts[k].number); a.run(60000); } a.run(420000);
    int fr = 0, live = 0, want = 0; for (auto m : n) for (int k = 0; k < m->nContacts; k++) fr += m->contacts[k].state == FRIENDS; CHECK(fr == 132);
    for (int i = 0; i < 12; i++) for (int k = 0; k < 8; k++) want += n[i]->share(n[i]->contacts[k].number, 0); CHECK(!n[0]->share(n[0]->contacts[9].number, 0));
    for (int s = 0; s < 360; s++) { for (int i = 0; i < 12; i++) { Fix f; f.ok = true; f.lat = 436000000 + i * 10000 + s * 1000; f.lon = -795000000; n[i]->setFix(f); } a.run(5000); }
    for (int i = 0; i < 12; i++) for (int k = 0; k < 8; k++) live += n[i]->contacts[k].sharing && [&] { for (auto m : n) if (m->number == n[i]->contacts[k].number) return m->find(n[i]->number)->live && now_ - m->find(n[i]->number)->posAt < 60000; return false; }(); printf("  %d of %d live views fresh, %d packets, %d receptions lost to collisions\n", live, want, a.sent, a.crashed); CHECK(live >= want * 95 / 100); }
  puts("two months without a friend"); { Air a; Node *p = a.u[a.add("A")]->n, *q = a.u[a.add("B")]->n; a.run(9000); p->add(q->number); a.run(9000); q->add(p->number); a.run(60000); Fix f; f.ok = true; f.lat = 436000000; f.lon = -795000000; p->setFix(f); p->share(q->number, 0); for (int i = 0; i < 60 && !q->find(p->number)->live; i++) a.run(10000);
    a.u[0]->on = false; Contact* c = q->find(p->number); CHECK(c->live && c->heardAt); uint32_t least = ~0u; for (int h = 0; h < 24 * 60; h++) { now_ += 3600000; q->loop(); if (h > 24) least = std::min(least, std::min(now_ - c->posAt, now_ - c->lastSeen())); } CHECK(!c->live && least > 80000000u); }
  puts("left and right hand"); { H h; { Node a(h); a.begin(7); CHECK(!a.rightHand && a.relay == 1); a.setRelay(2); a.setRightHand(true); a.visible = false; for (int i = 0; i < 100; i++) { now_ += 100; a.loop(); } } { Node b(h); b.begin(8); CHECK(b.rightHand && b.relay == 2 && !b.visible); b.setRightHand(false); for (int i = 0; i < 100; i++) { now_ += 100; b.loop(); } } { Node c(h); c.begin(9); CHECK(!c.rightHand && c.relay == 2 && !c.visible); } }
  printf(fails ? "%d FAILED\n" : "all passed\n", fails); return fails;
}
