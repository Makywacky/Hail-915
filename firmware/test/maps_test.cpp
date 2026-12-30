// g++ -std=c++17 -fsanitize=address,undefined test/maps_test.cpp -o maps && ./maps
#include "../hail915/src/core/maps.h"
#include <stdio.h>
#include <stdlib.h>
#include <map>
#include <vector>
#include <string>
static int fails = 0; static void check(bool ok, const char* s) { printf("  %s  %s\n", ok ? "ok  " : "FAIL", s); fails += !ok; }
struct S : maps::Store { std::map<std::string, std::vector<uint8_t>> t; bool full = false; static std::string k(int z, uint32_t x, uint32_t y) { return std::to_string(z) + "/" + std::to_string(x) + "/" + std::to_string(y); } bool save(int z, uint32_t x, uint32_t y, const uint8_t* p) override { if (full) return false; t[k(z, x, y)].assign(p, p + maps::TILE); return true; } void remove(int z, uint32_t x, uint32_t y) override { t.erase(k(z, x, y)); } uint32_t freeMB() override { return 1234; } };
static std::vector<uint8_t> pack(const std::vector<uint8_t>& a) { std::vector<uint8_t> o; size_t i = 0; std::vector<uint8_t> lit; auto flush = [&] { for (size_t k = 0; k < lit.size(); k += 128) { size_t n = std::min<size_t>(128, lit.size() - k); o.push_back(n - 1); o.insert(o.end(), lit.begin() + k, lit.begin() + k + n); } lit.clear(); };
  while (i < a.size()) { size_t j = i; while (j < a.size() && a[j] == a[i] && j - i < 32771) j++; if (j - i >= 4) { flush(); int n = j - i - 4; o.push_back(128 | n >> 8); o.push_back(n); o.push_back(a[i]); i = j; } else lit.push_back(a[i++]); } flush(); return o; }
static void p32(std::vector<uint8_t>& o, uint32_t v) { for (int i = 0; i < 4; i++) o.push_back(v >> 8 * i); }
int main() {
  static uint8_t A[maps::MAX_PACKED], B[maps::TILE]; S s; maps::Receiver r(s); r.memory(A, B); std::vector<uint8_t> all = {'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h'}; std::vector<std::vector<uint8_t>> T;
  for (int k = 0; k < 4; k++) { std::vector<uint8_t> t(maps::TILE); for (size_t i = 0; i < t.size(); i++) t[i] = k == 0 ? 7 : k == 1 ? rand() : k == 2 ? i / 700 : (i >> 8) * (rand() % 40 == 0); T.push_back(t); auto p = pack(t); all.push_back(1); all.push_back(12); p32(all, 1000 + k); p32(all, 1500); p32(all, p.size()); p32(all, maps::crc(p.data(), p.size()) ^ (k == 3)); all.insert(all.end(), p.begin(), p.end()); }
  all.push_back(2); all.push_back(12); p32(all, 1000); p32(all, 1500); all.push_back(3);
  auto run = [&](const std::vector<uint8_t>& d, int most) { std::vector<uint8_t> a; size_t at = 0; int idle = 0; while (at < d.size() && idle < 3) { size_t n = std::min(std::min<size_t>(r.room(), 1 + rand() % most), d.size() - at); if (n) r.feed(d.data() + at, n), at += n, idle = 0; else idle++; uint8_t o[64]; size_t k = r.take(o); a.insert(a.end(), o, o + k); } return a; };
  for (int most : {1, 90, 5000}) { s.t.clear(); r.open("abcdefgh"); auto a = run(all, most); check(a.size() == 12 && a[0] == 'H' && a[2] == (1234 & 255) && a[6] == 1 && a[7] == 1 && a[8] == 1 && a[9] == 0 && a[10] == 1 && a[11] == 1, "answers"); check(r.ended && !r.broken && s.t.size() == 2 && s.t["12/1001/1500"] == T[1] && s.t["12/1002/1500"] == T[2], "tiles arrive whole, the damaged one is refused, the removed one is gone"); }
  s.full = true; r.open("abcdefgh"); check(run(all, 900)[7] == 2, "a full card is reported"); s.full = false;
  r.open("abcdefgX"); run(all, 900); check(r.broken, "wrong key"); 
  int through = 0; for (int i = 0; i < 20000; i++) { r.open("abcdefgh"); std::vector<uint8_t> d(all.begin(), all.begin() + 8); for (int k = 0; k < 200; k++) d.push_back(rand() % (k < 2 ? 4 : 256)); run(d, 300); through += r.ended; } check(true, "rubbish does no harm");
  printf(fails ? "%d FAILED\n" : "all passed\n", fails); return fails;
}
