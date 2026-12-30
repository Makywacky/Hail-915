// A Hail and three friends inside a computer, with the phone link on a network port instead of Bluetooth. The app's own tests talk to this,
// so they run against the same code as the real thing. g++ -std=c++17 test/fake_hail.cpp hail915/src/core/{node,seal,secret,phone}.cpp -o fake && ./fake 9150
#include "../hail915/src/core/phone.h"
#include "../hail915/src/core/maps.h"
#include <string>
#include <sys/stat.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <math.h>
#include <netinet/tcp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
using namespace msg;
static uint32_t now_ = 5000, sd = 915; static const int N = 4;
struct M : Hal { uint32_t ms() override { return now_; } uint32_t rnd() override { sd ^= sd << 13; sd ^= sd >> 17; sd ^= sd << 5; return sd; } uint32_t epoch() override { return time(nullptr); } };
// Takes maps like the real one, on the next port, into /tmp/hail-card
struct Card : maps::Store { int saved = 0, removed = 0; static std::string path(int z, uint32_t x, uint32_t y) { return "/tmp/hail-card/" + std::to_string(z) + "/" + std::to_string(x) + "/" + std::to_string(y) + ".til"; }
  bool save(int z, uint32_t x, uint32_t y, const uint8_t* t) override { std::string p = "/tmp/hail-card"; mkdir(p.c_str(), 0755); mkdir((p += "/" + std::to_string(z)).c_str(), 0755); mkdir((p += "/" + std::to_string(x)).c_str(), 0755); FILE* f = fopen(path(z, x, y).c_str(), "wb"); if (!f) return false; fwrite(t, 1, maps::TILE, f); fclose(f); saved++; return true; }
  void remove(int z, uint32_t x, uint32_t y) override { unlink(path(z, x, y).c_str()); removed++; } uint32_t freeMB() override { return 7000; } };
static M m[N]; static Node* n[N]; static uint8_t pkt[N][256]; static size_t len[N]; static uint32_t endAt[N], nextAt[N]; static double lat[N] = {43.6205, 43.6262, 43.6121, 43.6302}, lon[N] = {-79.5132, -79.4988, -79.5321, -79.5250};
static void gps(int i) { Fix f; f.ok = true; f.lat = lat[i] * 1e7; f.lon = lon[i] * 1e7; f.battery = 80 - 7 * i; f.kmh = i == 1 ? 14 : 0; n[i]->setFix(f); }
static void air() {
  for (int i = 0; i < N; i++) { n[i]->loop();
    if (len[i]) { if (now_ >= endAt[i]) { for (int j = 0; j < N; j++) if (j != i) n[j]->received(pkt[i], len[i], -(70 + (int)(metres(n[i]->fix, n[j]->fix) / 60))); len[i] = 0; nextAt[i] = now_ + 60 + m[i].rnd() % 200; } continue; }
    if (now_ < nextAt[i]) continue; bool busy = false; for (int j = 0; j < N; j++) busy |= j != i && len[j]; if (busy) { nextAt[i] = now_ + 40 + m[i].rnd() % 160; continue; }
    if ((len[i] = n[i]->nextReply(pkt[i])) || (len[i] = n[i]->nextPacket(pkt[i]))) endAt[i] = now_ + 200 + len[i] * 8; }
}
int main(int argc, char** argv) {
  signal(SIGPIPE, SIG_IGN); int port = argc > 1 ? atoi(argv[1]) : 9150; bool fresh = argc > 2; const char* nm[] = {"Max", "Alex", "Sam", "Kim"};
  for (int i = 0; i < N; i++) { n[i] = new Node(m[i]); n[i]->begin(i + 1); if (i || !fresh) n[i]->setName(nm[i]); gps(i); }
  auto run = [&](int ms) { for (; ms > 0; ms -= 10) { now_ += 10; air(); } }; run(8000);
  if (!fresh) { n[0]->add(n[1]->number); run(5000); n[1]->accept(n[0]->number); run(5000); n[1]->share(n[0]->number, 0); n[1]->sendText(n[0]->number, "Hey, I turned on live location"); run(9000); n[0]->sendText(n[1]->number, "Got it, I see you on the map"); run(5000); n[1]->sendText(n[0]->number, "Meet at the pier at 5?"); n[2]->add(n[0]->number); run(9000); }
  Phone ph(*n[0], m[0]); ph.battery = 82; ph.satellites = 9; ph.version = "test"; ph.restAfter = 45000; ph.warnMs = 15000; uint32_t asleepTill = 0; char num[12]; numberText(n[0]->number, num); printf("Hail %s on port %d, Sam is %u, Kim is %u\n", num, port, (unsigned)n[2]->number, (unsigned)n[3]->number); fflush(stdout);
  int s = socket(AF_INET, SOCK_STREAM, 0), one = 1, c = -1; setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one); sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons(port); a.sin_addr.s_addr = htonl(INADDR_ANY); if (bind(s, (sockaddr*)&a, sizeof a) || listen(s, 1)) { perror("port"); return 1; } fcntl(s, F_SETFL, O_NONBLOCK);
  static Card card; static uint8_t packed[maps::MAX_PACKED], tile[maps::TILE]; static maps::Receiver rx(card); rx.memory(packed, tile); int ms = socket(AF_INET, SOCK_STREAM, 0), mc = -1; bool cut = false; setsockopt(ms, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one); a.sin_port = htons(port + 1); if (bind(ms, (sockaddr*)&a, sizeof a) || listen(ms, 1)) { perror("map port"); return 1; } fcntl(ms, F_SETFL, O_NONBLOCK);
  int heard[N] = {0}; for (int i = 0; i < N; i++) heard[i] = n[i]->nMessages; uint32_t moveAt = 0; timespec t0; clock_gettime(CLOCK_MONOTONIC, &t0); uint32_t from = now_;
  while (true) {
    timespec t; clock_gettime(CLOCK_MONOTONIC, &t); uint32_t want = from + (t.tv_sec - t0.tv_sec) * 1000 + (t.tv_nsec - t0.tv_nsec) / 1000000; while ((int32_t)(want - now_) > 0) { now_ += 5; air(); }
    for (int i = 1; i < N; i++) { for (int k = 0; k < n[i]->nContacts; k++) if (n[i]->contacts[k].state == ASKS_ME) n[i]->accept(n[i]->contacts[k].number);      // friends accept, and answer every text
      if (n[i]->nMessages > heard[i]) { Message& x = n[i]->messages[heard[i]++]; if (x.state == INCOMING) { char r[TEXT_LEN + 1]; snprintf(r, sizeof r, "Copy: %.140s", x.text); uint32_t to = x.number; n[i]->sendText(to, r); heard[i] = n[i]->nMessages; } } }
    if (now_ - moveAt > 3000) { moveAt = now_; double w = now_ / 60000.0; lat[1] = 43.6262 + .003 * sin(w); lon[1] = -79.4988 + .004 * cos(w); gps(1); gps(0); }
    if (ph.open() && ph.mayStandby(ph.wifi == 1) && n[0]->readyToSleep(ph.restAfter)) { close(c); c = -1; ph.closed(); asleepTill = now_ + 9000; puts("standby"); fflush(stdout); }      // sleeps for 9 s, then someone presses its button
    if (asleepTill && now_ >= asleepTill) { asleepTill = 0; n[0]->wokeUp(true); puts("awake"); fflush(stdout); }
    if (c < 0 && !asleepTill) { c = accept(s, nullptr, nullptr); if (c >= 0) { fcntl(c, F_SETFL, O_NONBLOCK); setsockopt(c, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one); ph.opened(); puts("phone connected"); fflush(stdout); } }
    ph.cardFree = 7000; if (ph.wifiAsked != (ph.wifi == 1)) { ph.wifi = ph.wifiAsked; ph.wifiPort = port + 1; ph.wifiKey = "testkey1"; ph.wifiName = "Hail test"; ph.wifiPass = "not used"; printf("map Wi-Fi %s\n", ph.wifiAsked ? "on" : "off"); fflush(stdout); }
    if (mc < 0 && ph.wifi == 1) { mc = accept(ms, nullptr, nullptr); if (mc >= 0) { fcntl(mc, F_SETFL, O_NONBLOCK); rx.open("testkey1"); } }
    if (mc >= 0) for (int k = 0; k < 200; k++) { uint8_t b[4096]; size_t z = rx.room(); if (z > sizeof b) z = sizeof b; ssize_t g = z ? read(mc, b, z) : -1; if (g > 0) rx.feed(b, g); size_t w = rx.take(b); if (w && write(mc, b, w)) {}
      if (!cut && card.saved == 20) { cut = true; close(mc); mc = -1; puts("connection cut on purpose"); break; }       // once, to see whether the app goes on where it was
      if (g == 0 || rx.broken || rx.ended) { printf("map: %d tiles saved, %d removed%s\n", card.saved, card.removed, rx.broken ? ", BROKEN" : ""); fflush(stdout); close(mc); mc = -1; break; } if (g < 0) break; }
    if (c >= 0) {
      uint8_t b[512]; ssize_t k = read(c, b, sizeof b); if (k > 0) ph.feed(b, k); else if (k == 0) { close(c); c = -1; ph.closed(); puts("phone left"); fflush(stdout); }
      size_t z; if (c >= 0 && (z = ph.take(b, 180))) for (size_t at = 0; at < z;) { ssize_t w = write(c, b + at, z - at); if (w > 0) at += w; else usleep(1000); }
    }
    usleep(4000);
  }
}
