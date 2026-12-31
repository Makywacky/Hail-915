// What the screen does with a text that arrives in your pocket. g++ -std=c++17 test/ui_test.cpp hail915/src/core/{node,seal,secret,ui,gfx}.cpp -o u && ./u
#include "../hail915/src/core/ui.h"
#include <stdio.h>
#include <string>
#include <vector>
using namespace msg;
static uint32_t now_ = 100000, sd = 99; static int fails = 0;
static void check(bool ok, const char* s) { printf("  %s  %s\n", ok ? "ok  " : "FAIL", s); fails += !ok; }
struct Mach : Hal, UiHal { int buzzes = 0; std::string disk; uint32_t ms() override { return now_; } uint32_t rnd() override { sd = sd * 1103515245 + 12345; return sd >> 4; } uint32_t epoch() override { return 1798000000 + now_ / 1000; }
  void save(const void* p, size_t n) override { disk.assign((const char*)p, n); } size_t load(void* p, size_t n) override { if (disk.size() > n) return 0; memcpy(p, disk.data(), disk.size()); return disk.size(); }
  bool readTile(int, int, int, uint8_t*) override { return false; } void buzz() override { buzzes++; } };
struct Dev { Mach h; Node n{h}; std::vector<uint16_t> px = std::vector<uint16_t>(320 * 480); Ui u{n, h, h, px.data()}; };
static void go(Dev& a, Dev& b, int ms) { for (int t = 0; t < ms; t += 100) { now_ += 100; for (Dev* d : {&a, &b}) { d->n.loop(); uint8_t p[256]; size_t k = d->n.nextReply(p); if (!k) k = d->n.nextPacket(p); if (k) (d == &a ? b : a).n.received(p, k, -82); } } }
static void tap(Dev& d, int x, int y) { d.u.draw(); d.u.touch(0, x, y); d.u.draw(); d.u.touch(2, x, y); d.u.draw(); }
int main() {
  static Dev a, b; a.n.begin(1); b.n.begin(2); a.n.setName("Max"); b.n.setName("Alex"); Node::befriend_(a.n, b.n); go(a, b, 20000);
  puts("a text while the screen is off"); a.u.draw(); int was = a.h.buzzes; b.n.sendText(a.n.number, "are you there"); go(a, b, 8000);
  check(a.u.waiting() == 1, "it counts as waiting without drawing anything, so the main program can switch the screen on"); a.u.draw(); check(a.h.buzzes == was + 1, "drawing buzzes once"); a.u.draw(); check(a.h.buzzes == was + 1, "and not again");
  puts("the chat was left open"); tap(a, 100, 85); check(a.u.waiting() == 0, "opening the chat reads it"); b.n.sendText(a.n.number, "hello?"); go(a, b, 8000); a.u.unseen = true; a.n.changed++; a.u.draw(); check(a.u.waiting() == 1, "in a pocket it stays unread");
  tap(a, 160, 150); check(a.u.waiting() == 0, "once touched it is read");
  puts("half-typed texts"); auto key = [&](int x, int y) { tap(a, x, y); };
  key(16, 325); key(48, 325); key(80, 325); key(28, 25); tap(a, 100, 85); int had = a.n.nMessages; key(280, 455); check(a.n.nMessages == had + 1 && std::string(a.n.messages[had].shown()) == "Qwe", "leaving the chat keeps what you typed");
  key(28, 25); tap(a, 100, 85); key(280, 455); check(a.n.nMessages == had + 1, "and once sent it is gone");
  for (int i = 0; i < 9; i++) key(16, 325); a.u.touch(0, 297, 412); for (int i = 0; i < 9; i++) { now_ += 100; a.u.draw(); } a.u.touch(2, 297, 412); a.u.draw(); had = a.n.nMessages; key(280, 455); check(a.n.nMessages == had + 1 && strlen(a.n.messages[had].text) == 4, "holding \"del\" goes on deleting");
  puts("gloves"); had = a.n.nMessages; a.u.touch(0, 16, 325); a.u.draw(); a.u.touch(1, 23, 333); a.u.draw(); a.u.touch(2, 23, 333); a.u.draw(); key(280, 455); check(a.n.nMessages == had + 1 && !strcmp(a.n.messages[had].text, "Q"), "a press that slips a little still counts");
  key(28, 25); tap(a, 200, 440); int z = a.u.zoom(); tap(a, 284, 212); check(a.u.zoom() == z + 1, "plus on the map"); tap(a, 284, 270); check(a.u.zoom() == z, "minus on the map"); tap(a, 243, 212); check(a.u.zoom() == z + 1, "just beside plus works too");
  puts("ready-made texts"); tap(a, 40, 440); tap(a, 100, 85); had = a.n.nMessages; tap(a, 270, 272); check(a.n.nMessages == had, "Quick opens the list and sends nothing yet"); tap(a, 160, 145); check(a.n.nMessages == had + 1 && !strcmp(a.n.messages[had].text, "On my way") && a.n.messages[had].number == b.n.number, "one press sends one");
  tap(a, 270, 272); tap(a, 28, 25); check(a.n.nMessages == had + 1, "going back sends nothing"); key(16, 325); tap(a, 270, 272); tap(a, 160, 145); check(a.n.nMessages == had + 1, "not in the way while you type"); key(297, 412);
  tap(a, 270, 272); tap(a, 160, 440); go(a, b, 100); check(!strcmp(a.n.messages[a.n.nMessages - 1].text, "I need help") && a.n.contacts[0].sharing, "asking for help also shares where you are"); a.n.stopSharing(b.n.number); key(28, 25);
  puts("settings survive a restart"); a.n.setVisible(false); go(a, b, 100); a.n.flush(); static Dev c; c.h.disk = a.h.disk; c.n.begin(1); check(!c.n.visible, "\"Show me nearby\" off stays off"); check(c.n.nMessages == a.n.nMessages, "and saved at once, without waiting");
  printf(fails ? "%d FAILED\n" : "all passed\n", fails); return fails;
}
