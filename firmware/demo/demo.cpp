// Three messengers in one browser page, with a simulated radio channel between them.
#include "../hail915/src/core/ui.h"
#include <stdlib.h>
#include <new>
using namespace msg;
#define EX(n) extern "C" __attribute__((export_name(#n)))
extern "C" __attribute__((import_module("env"), import_name("tile"))) int js_tile(int z, int x, int y, uint8_t* to);
static uint32_t now_ = 5000, sd = 1, epoch0 = 0; static const int N = 3;
struct M : Hal, UiHal { uint32_t ms() override { return now_; } uint32_t rnd() override { sd ^= sd << 13; sd ^= sd >> 17; sd ^= sd << 5; return sd; } uint32_t epoch() override { return epoch0 + now_ / 1000; } bool readTile(int z, int x, int y, uint8_t* t) override { return js_tile(z, x, y, t); } };
static M m[N]; static Node* n[N]; static Ui* u[N]; static uint16_t px[N][W * H]; static bool on[N] = {true, true, true};
static uint8_t pkt[N][256]; static size_t len[N]; static uint32_t endAt[N], nextAt[N]; static bool hit[N]; static double lat[N] = {52.0907, 52.0951, 52.0842}, lon[N] = {5.1214, 5.1105, 5.1290};
static void gps(int i) { Fix f; f.ok = true; f.lat = (int32_t)(lat[i] * 1e7); f.lon = (int32_t)(lon[i] * 1e7); f.battery = 80; n[i]->setFix(f); }
static void air() {
  for (int i = 0; i < N; i++) { n[i]->loop();
    if (len[i]) { if (now_ >= endAt[i]) { for (int j = 0; j < N; j++) if (j != i && on[i] && on[j] && !len[j] && !hit[i]) n[j]->received(pkt[i], len[i], -(60 + (int)(metres(n[i]->fix, n[j]->fix) / 60))); len[i] = 0; nextAt[i] = now_ + 60 + m[i].rnd() % 200; } continue; }
    if (now_ < nextAt[i]) continue; bool busy = false; for (int j = 0; j < N; j++) busy |= j != i && len[j] && on[i] && on[j]; if (busy) { nextAt[i] = now_ + 40 + m[i].rnd() % 160; continue; }
    if ((len[i] = n[i]->nextReply(pkt[i])) || (len[i] = n[i]->nextPacket(pkt[i]))) { endAt[i] = now_ + 60 + len[i] * 3; hit[i] = false; } }
}
EX(start) void start(uint32_t seed, uint32_t epoch) {
  sd = seed | 1; epoch0 = epoch; static const char* nm[] = {"Max", "Alex", "Sam"};
  for (int i = 0; i < N; i++) { n[i] = new Node(m[i]); n[i]->begin(i + 1); n[i]->setName(nm[i]); u[i] = new Ui(*n[i], m[i], m[i], px[i]); u[i]->battery = 82 - i * 13; u[i]->satellites = 9; gps(i); }
  auto run = [&](int ms) { for (; ms > 0; ms -= 20) { now_ += 20; air(); } };
  run(6000); n[0]->add(n[1]->number); run(4000); n[1]->accept(n[0]->number); run(5000); n[1]->share(n[0]->number, 0); n[1]->sendText(n[0]->number, "Hey, I turned on live location"); run(9000); n[0]->sendText(n[1]->number, "Got it, I see you on the map"); run(4000);
}
EX(step) void step(int ms) { for (; ms > 0; ms -= 10) { now_ += 10; air(); } }
EX(touch) void touch(int d, int k, int x, int y) { u[d]->touch(k, x, y); }
EX(draw) int draw(int d) { return u[d]->draw(); }
EX(pixels) uint16_t* pixels(int d) { return px[d]; }
EX(range) void range(int d, int v) { on[d] = v; }
EX(place) void place(int d, double la, double lo) { lat[d] = la; lon[d] = lo; gps(d); n[d]->changed++; }
EX(sending) int sending(int d) { return len[d] ? pkt[d][2] & 15 : 0; }
