// Draws the real screens on a computer, by touching them like a person would.
#include "../hail915/src/core/ui.h"
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>
using namespace msg; static uint32_t now_ = 100000, sd = 99;
struct H : Hal, UiHal { std::string dir; uint32_t ms() override { return now_; } uint32_t rnd() override { sd = sd * 1103515245 + 12345; return sd >> 4; } uint32_t epoch() override { return 1798000000 + now_ / 1000; }
  bool readTile(int z, int x, int y, uint8_t* t) override { char p[200]; snprintf(p, 200, "%s/maps/%d/%d/%d.til", dir.c_str(), z, x, y); FILE* f = fopen(p, "rb"); if (!f) return false; bool ok = fread(t, 1, TILE, f) == TILE; fclose(f); return ok; } } h;
struct Dev { Node n{h}; std::vector<uint16_t> px = std::vector<uint16_t>(W * H * 0 + 320 * 480); Ui u{n, h, h, px.data()}; };
static void go(std::vector<Dev*> d, int ms) { for (int t = 0; t < ms; t += 100) { now_ += 100; for (Dev* a : d) { a->n.loop(); uint8_t b[256]; size_t k = a->n.nextPacket(b); if (k) for (Dev* c : d) if (c != a) c->n.received(b, k, -82); } } }
static void shot(Dev& d, const char* n) { d.u.draw(); d.n.changed++; d.u.draw(); std::string p = std::string("/tmp/shots/") + n + ".raw"; FILE* f = fopen(p.c_str(), "wb"); fwrite(d.px.data(), 2, 320 * 480, f); fclose(f); }
static void tap(Dev& d, int x, int y) { d.u.draw(); d.u.touch(0, x, y); d.u.draw(); d.u.touch(2, x, y); d.u.draw(); }
static void type(Dev& d, const char* s) { static const char* R[] = {"qwertyuiop", "asdfghjkl", "zxcvbnm"}; for (; *s; s++) { if (*s == ' ') { tap(d, 120, 456); continue; } for (int r = 0; r < 3; r++) if (const char* q = strchr(R[r], *s | 32)) { int n = strlen(R[r]); tap(d, (320 - n * 32) / 2 + (q - R[r]) * 32 + 16, 322 + r * 44); } } }
int main(int c_, char** v) { h.dir = c_ > 1 ? v[1] : ""; Dev a, b, c, e; Dev* D[] = {&a, &b, &c, &e}; for (int i = 0; i < 4; i++) { D[i]->n.begin(i + 1); D[i]->u.battery = 80 - i * 9; D[i]->u.satellites = 9; }
  shot(a, "1-setup"); type(a, "max"); shot(a, "2-setup-typed"); tap(a, 280, 456); shot(a, "3-friends-empty"); b.n.setName("Alex"); c.n.setName("Sam"); e.n.setName("Zo\xC3\xA9"); go({&a, &b, &c, &e}, 9000);
  tap(a, 86, 78); char num[12]; numberText(b.n.number, num); for (char* p = num; *p; p++) if (*p != '-') { int k = *p - '0', i = k ? k - 1 : 10; tap(a, 72 + i % 3 * 88, 156 + i / 3 * 62); } shot(a, "4-add"); tap(a, 160, 416); shot(a, "5-name"); tap(a, 280, 456); go({&a, &b, &c, &e}, 9000); shot(a, "6-asked"); shot(b, "7-request"); 
  tap(b, 120, 440); shot(b, "7-request"); tap(b, 90, 194); go({&a, &b, &c, &e}, 9000); c.n.add(a.n.number); go({&a, &b, &c, &e}, 9000); a.n.accept(c.n.number); a.n.lookNearby(); go({&a, &b, &c, &e}, 9000); 
  Fix f; f.ok = true; f.battery = 80; double L[4][2] = {{52.0907, 5.1214}, {52.0951, 5.1105}, {52.0842, 5.1290}, {52.1000, 5.13}}; for (int i = 0; i < 4; i++) { f.lat = L[i][0] * 1e7; f.lon = L[i][1] * 1e7; D[i]->n.setFix(f); }
  b.n.share(a.n.number, 0); c.n.share(a.n.number, 3600); go({&a, &b, &c, &e}, 20000); tap(a, 20, 25); tap(a, 40, 440); tap(a, 100, 85); shot(a, "7b-chat-empty"); tap(a, 270, 272); shot(a, "7c-quick"); tap(a, 28, 25); type(a, "where are you"); shot(a, "8-chat-typing"); tap(a, 280, 456); go({&a, &b, &c, &e}, 4000); b.n.sendText(a.n.number, "At the bridge next to the tower. Come over, I am sharing my position with you."); c.n.sendText(a.n.number, "Two minutes"); go({&a, &b, &c, &e}, 6000); a.n.sendText(b.n.number, "On my way"); shot(a, "9-chat"); tap(a, 20, 25); shot(a, "10-chats");
  tap(a, 200, 440); shot(a, "11-map"); tap(a, 288, h.dir.size() ? 384 : 0); shot(a, "12-map-fit"); tap(a, 160, 440); 
  { tap(a, 120, 440); shot(a, "13-friends"); tap(a, 100, 140); shot(a, "14-contact"); tap(a, 160, 216); shot(a, "15-share"); tap(a, 160, 190); shot(a, "16-contact"); tap(a, 160, 292); shot(a, "17-onmap"); tap(a, 280, 440); shot(a, "18-me"); tap(a, 120, 440); tap(a, 230, 78); go({&a, &b, &c, &e}, 5000); shot(a, "19-nearby"); }
}
