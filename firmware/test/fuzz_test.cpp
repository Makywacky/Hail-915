// Damaged, forged and mixed-up packets, random taps on the phone and restarts, for as long as you like. Meant to be built with the checks of the compiler:
// g++ -std=c++17 -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all test/fuzz_test.cpp hail915/src/core/{node,seal,secret,phone,ui,gfx}.cpp -o f && ./f [random number] [rounds]
#include "../hail915/src/core/phone.h"
#include "../hail915/src/core/ui.h"
#include "../hail915/src/core/maps.h"
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>
#include <memory>
#include <algorithm>
using namespace msg;
static uint32_t now_ = 100000, sd = 99; static uint32_t rnd_() { sd ^= sd << 13; sd ^= sd >> 17; sd ^= sd << 5; return sd; }
struct Mach : Hal, UiHal { std::string disk; uint32_t ms() override { return now_; } uint32_t rnd() override { return rnd_(); } uint32_t epoch() override { return 1798000000 + now_ / 1000; }
  void save(const void* p, size_t n) override { disk.assign((const char*)p, n); } size_t load(void* p, size_t n) override { if (disk.size() > n) return 0; memcpy(p, disk.data(), disk.size()); return disk.size(); }
  bool readTile(int, int, int, uint8_t* t) override { if (rnd_() & 1) return false; memset(t, 7, TILE); return true; } };
struct Dev { Mach h; std::unique_ptr<Node> n; std::vector<uint16_t> px = std::vector<uint16_t>(320 * 480); std::unique_ptr<Ui> u; std::unique_ptr<Phone> p; int id;
  void start() { p.reset(); u.reset(); n.reset(new Node(h)); n->begin(id); u.reset(new Ui(*n, h, h, px.data())); p.reset(new Phone(*n, h)); p->opened(); uint8_t hi[] = {2, 0, 1, 1}; p->feed(hi, 4); } };
struct Pkt { std::vector<uint8_t> d; uint8_t how; };
int main(int argc, char** argv) {
  if (argc > 1) sd = atoi(argv[1]) * 7919 + 1; int rounds = argc > 2 ? atoi(argv[2]) : 60000; static Dev d[4]; const int N = 4; for (int i = 0; i < N; i++) { d[i].id = i + 1; d[i].start(); if (i < 3) d[i].n->setName(std::string(1, 'A' + i).c_str()); }
  Node::befriend_(*d[0].n, *d[1].n); Node::befriend_(*d[0].n, *d[2].n); std::vector<Pkt> old; size_t got = 0, sent = 0;
  for (int r = 0; r < rounds; r++) {
    now_ += rnd_() % 50 ? rnd_() % 400 : rnd_() % 200000; Dev& a = d[rnd_() % N]; uint8_t b[300], how = 0; a.n->loop(); size_t k = a.n->nextReply(b); if (!k) k = a.n->nextPacket(b); how = a.n->mode; if (!k) { k = a.n->nextTalk(b, how); }
    if (k > (size_t)MAX_PACKET) { printf("too long: %zu\n", k); return 1; } if (k) { sent++; if (old.size() < 400) old.push_back({{b, b + k}, how}); else old[rnd_() % 400] = {{b, b + k}, how}; }
    if (!k || rnd_() % 8 == 0) { if (rnd_() % 3 && old.size()) { Pkt& o = old[rnd_() % old.size()]; k = o.d.size(); memcpy(b, o.d.data(), k); how = o.how; } else { k = rnd_() % (MAX_PACKET + 1); for (size_t i = 0; i < k; i++) b[i] = rnd_(); if (k > 2) { b[0] = 'M'; b[1] = 'z'; b[2] = (rnd_() & 1 ? 0x50 : 0x60) | (rnd_() & 15); } } }
    if (rnd_() % 4 == 0 && k > 3) { int m = 1 + rnd_() % 4; while (m--) b[2 + rnd_() % (k - 2)] = rnd_(); if (rnd_() % 3 == 0) k = rnd_() % (k + 1); }      // damaged on the way
    for (Dev& x : d) if (&x != &a && rnd_() % 5) { std::vector<uint8_t> copy(b, b + k); x.n->received(copy.data(), k, -60 - (int)(rnd_() % 70), how | (rnd_() % 9 ? 0 : 0x80)); if (rnd_() % 10 == 0) x.n->wakesMe(copy.data(), k, rnd_() % 3 ? now_ / 1000 : rnd_()); got++; }
    Dev& u = d[rnd_() % N]; switch (rnd_() % 24) {      // the person holding it
      case 0: case 1: { int x = rnd_() % 320, y = rnd_() % 480; u.u->draw(); u.u->touch(0, x, y); if (rnd_() % 4 == 0) u.u->touch(1, rnd_() % 320, rnd_() % 480); u.u->draw(); u.u->touch(2, x, y); u.u->draw(); break; }
      case 2: { Dev& v = d[rnd_() % N]; u.n->add(v.n->number); break; }
      case 3: if (u.n->nContacts) u.n->accept(u.n->contacts[rnd_() % u.n->nContacts].number); break;
      case 4: case 5: if (u.n->nContacts) { std::string s(rnd_() % 161, 'x'); for (char& c : s) c = 32 + rnd_() % 224; u.n->sendText(u.n->contacts[rnd_() % u.n->nContacts].number, s.c_str()); } break;
      case 6: if (u.n->nContacts) u.n->share(u.n->contacts[rnd_() % u.n->nContacts].number, rnd_() % 3 * 60); break;
      case 7: { Fix f; f.ok = rnd_() % 5; f.lat = (int32_t)rnd_() % 900000000; f.lon = (int32_t)rnd_() % 1800000000; u.n->setFix(f); break; }
      case 8: if (rnd_() % 30 == 0 && u.n->nContacts) u.n->remove(u.n->contacts[rnd_() % u.n->nContacts].number); break;
      case 9: if (rnd_() % 40 == 0) { if (rnd_() & 1) u.n->flush(); u.start(); } break;                                    // power off and on
      case 10: if (rnd_() % 400 == 0 && u.h.disk.size()) { u.h.disk[rnd_() % u.h.disk.size()] = rnd_(); if (rnd_() & 1) u.h.disk.resize(rnd_() % u.h.disk.size()); u.start(); } break;      // a damaged file
      case 11: if (u.n->nContacts) { static uint8_t c[MAX_CLIP]; u.n->sendClip(u.n->contacts[rnd_() % u.n->nContacts].number, c, 1 + rnd_() % MAX_CLIP); } break;
      case 12: if (u.n->nContacts) u.n->talkStart(u.n->contacts[rnd_() % u.n->nContacts].number); break;
      case 13: case 14: { uint8_t f[45] = {1, 2, 3}; for (int i = rnd_() % 30; i--;) u.n->talkFrame(u.n->quality(), f); break; }
      case 15: u.n->talkStop(); break;
      case 16: case 17: { uint8_t f[260]; size_t l = 1 + rnd_() % 40; f[0] = l; f[1] = 0; for (size_t i = 0; i < l; i++) f[2 + i] = rnd_(); f[2] = rnd_() % 19; if (u.n->nContacts && l > 5) { uint32_t w = u.n->contacts[rnd_() % u.n->nContacts].number; memcpy(f + 3, &w, 4); } if (rnd_() % 6 == 0) f[rnd_() % (l + 2)] = rnd_(); std::vector<uint8_t> c(f, f + l + 2); u.p->feed(c.data(), c.size()); if (!u.p->open()) { u.p->opened(); uint8_t hi[] = {2, 0, 1, 1}; u.p->feed(hi, 4); } break; }
      case 18: case 19: { uint8_t o[180]; for (int i = 0; i < 20; i++) u.p->take(o, sizeof o); u.p->mayStandby(false); break; }
      case 20: if (u.n->readyToSleep()) u.n->wokeUp(rnd_() & 1); break;
      case 21: u.n->nextTalk(b, how); u.n->names((uint32_t*)std::vector<uint32_t>(4).data()); u.n->voiceMode(); u.n->urgent(); u.n->earClear(); u.n->nextClear(); u.n->beingRepaired(); u.n->met(); break;
      default: break;
    }
    for (Dev& x : d) if (x.n->nContacts < 0 || x.n->nContacts > MAX_CONTACTS || x.n->nMessages < 0 || x.n->nMessages > MAX_MESSAGES) { puts("counts are wrong"); return 1; }
  }
  // map tiles with rubbish in them
  struct St : maps::Store { bool save(int, uint32_t, uint32_t, const uint8_t*) override { return true; } void remove(int, uint32_t, uint32_t) override {} uint32_t freeMB() override { return 1; } } st; std::vector<uint8_t> pk(maps::MAX_PACKED), tl(maps::TILE);
  for (int r = 0; r < rounds / 20; r++) { maps::Receiver rx(st); rx.memory(pk.data(), tl.data()); rx.open("testkey1"); auto put = [&](std::vector<uint8_t> v) { size_t i = 0; while (i < v.size() && rx.room()) { size_t z = std::min(rx.room(), v.size() - i); rx.feed(v.data() + i, z); i += z; uint8_t o[64]; rx.take(o); } }; const char* key = "testkey1"; put(std::vector<uint8_t>(key, key + 8)); for (int i = 0; i < 5; i++) { std::vector<uint8_t> v(rnd_() % 4000); for (auto& x : v) x = rnd_(); if (v.size() > 20) { v[0] = 1 + rnd_() % 2; v[1] = rnd_() % 3; memset(&v[2], 0, 8); v[10] = rnd_(); v[11] = rnd_() % 12; v[12] = v[13] = 0; uint32_t l = v[10] | v[11] << 8; if (18 + l <= v.size()) { uint32_t c = maps::crc(&v[18], l); memcpy(&v[14], &c, 4); } } put(v); } }
  printf("%zu packets sent, %zu received, nothing broke\nall passed\n", sent, got); return 0;
}
