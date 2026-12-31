#define main ui_main
#include "test/ui_test.cpp"
#undef main
static void ppm(Dev& d, const char* n) { d.u.draw(); char f[80]; snprintf(f, 80, "/tmp/w/v/p_%s.ppm", n); FILE* o = fopen(f, "wb"); fprintf(o, "P6 320 480 255\n"); for (uint16_t v : d.px) { uint16_t c = v; fputc((c >> 11) * 255 / 31, o); fputc((c >> 5 & 63) * 255 / 63, o); fputc((c & 31) * 255 / 31, o); } fclose(o); }
int main() { static Dev a, b; a.u.battery = 72; a.n.begin(1); b.n.begin(2); ppm(a, "00setup"); a.n.setName("Sam"); b.n.setName("Alex"); Node::befriend_(a.n, b.n); go(a, b, 20000);
 Fix f; f.ok = true; f.lat = 436205000; f.lon = -795132000; a.n.setFix(f); f.lat += 90000; f.lon += 120000; b.n.setFix(f); b.n.share(a.n.number, 0);
 b.n.sendText(a.n.number, "Hey, are you there? I am at the boat launch"); go(a, b, 9000); now_ += 2000000; a.n.loop(); b.n.loop(); a.n.sendText(b.n.number, "On my way, 10 minutes"); go(a, b, 9000); b.n.sendText(a.n.number, "ok"); go(a, b, 9000);
 now_ += 1000000; go(a, b, 1000); ppm(a, "01chats"); tap(a, 100, 85); for (int x : {16, 48, 80}) tap(a, x, 325); ppm(a, "02chat"); tap(a, 28, 25); tap(a, 120, 450); ppm(a, "03friends"); tap(a, 40, 450); ppm(a, "02zchats"); tap(a, 120, 450); tap(a, 100, 145); ppm(a, "04contact"); tap(a, 100, 222); ppm(a, "05share"); tap(a, 28, 25); tap(a, 28, 25); tap(a, 60, 70); tap(a, 60, 150); tap(a, 150, 150); ppm(a, "06add"); tap(a, 28, 25); tap(a, 240, 78); ppm(a, "07nearby"); tap(a, 28, 25); tap(a, 200, 450); ppm(a, "08map"); tap(a, 280, 450); ppm(a, "09me"); }
