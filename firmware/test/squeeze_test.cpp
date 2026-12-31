// Compressed texts come out as they went in. g++ -std=c++17 -O2 test/squeeze_test.cpp -o q && ./q [random number] [file with texts]
#include "../hail915/src/core/squeeze.h"
#include <chrono>
#include <fstream>
#include <initializer_list>
#include <stdio.h>
#include <string>
static int fails = 0; static void check(bool ok, const char* s) { if (!ok || strlen(s)) printf("  %s  %s\n", ok ? "ok  " : "FAIL", s); fails += !ok; }
static uint32_t sd = 1; static uint32_t rnd() { sd = sd * 1664525u + 1013904223u; return sd >> 8; }
static size_t both(const std::string& t, size_t room = 160) { uint8_t p[170]; char s[170]; memset(p, 0xEE, sizeof p); size_t n = squeeze::pack(t.c_str(), p, room); if (!n) return t.size(); if (n >= t.size() || !squeeze::Model::packed(p, n) || p[room] != 0xEE) { fails++; printf("  FAIL  length\n"); } size_t l = squeeze::unpack(p, n, s, 160); if (std::string(s) != t || l != t.size()) { fails++; printf("  FAIL  %s -> %s\n", t.c_str(), s); } return n; }
int main(int argc, char** v) {
  sd = argc > 1 ? atoi(v[1]) : 1; uint32_t h = 2166136261u; for (const char* p : {words::LIST, squeeze::SENTENCES}) for (; *p; p++) h = (h ^ (uint8_t)*p) * 16777619u; printf("  format %08x\n", h);
  auto t0 = std::chrono::steady_clock::now(); squeeze::learn(); printf("  learning took %.0f ms here\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
  size_t raw = 0, out = 0; for (const char* s : {"Just crossed the creek, heading up to the stand now", "Two does and a small buck moving west along the fence line", "Is the coffee ready?", "Leaving the lake, back at the cottage by 4", "Trail is flooded past the second bridge, we turned back", "Snow is deep here, bring the snowshoes", "How is the ice near the point?", "Got a flat tire on concession 9, bring the jack", "Left the canoe at the portage, walking out", "Meet here: 45.33187, -79.21655"}) { size_t n = both(s), l = strlen(s); raw += l; out += n; printf("  %2zu -> %2zu  %s\n", l, n, s); }
  check(out * 10 < raw * 5, "ordinary texts get less than half as long");
  uint8_t p[200]; size_t n = squeeze::pack("Is the coffee ready?", p, 160); uint32_t k = 2166136261u; for (size_t i = 0; i < n; i++) k = (k ^ p[i]) * 16777619u; printf("  check %zu %08x\n", n, k); check(h == 0x867027d4u && k == 0x5799bc15u, "the format is still the same");
  for (int i = 0; i < 4000; i++) { std::string s; int l = 1 + rnd() % 160, kind = rnd() % 4; for (int j = 0; j < l; j++) s += kind == 0 ? char(32 + rnd() % 95) : kind == 1 ? char(128 + rnd() % 128) : kind == 2 ? char('a' + rnd() % 3) : "  eeetaoinshrdlu.,?ABC019"[rnd() % 25]; both(s, 1 + rnd() % 160); } check(!fails, "4000 odd texts");
  { const char* q = squeeze::SENTENCES; std::string s; for (; *q; q++) if (*q == '\n') { both(s); s.clear(); } else s += *q; check(!fails, "every sentence it knows"); }
  char s[162]; for (int i = 0; i < 4000; i++) { uint8_t b[60]; int l = 1 + rnd() % 60; for (int j = 0; j < l; j++) b[j] = rnd(); s[161] = 77; size_t m = squeeze::unpack(b, l, s, 160); if (m > 160 || s[m] || s[161] != 77) { fails++; break; } } check(!fails, "nonsense does no harm"); check(both("Is the coffee ready?") == n, "and nothing is remembered");
  if (argc > 2) { std::ifstream f(v[2]); std::string l; size_t a = 0, b = 0, c = 0; while (std::getline(f, l)) if (l.size() && l.size() <= 160) { a += l.size(); b += both(l); c++; } printf("  %zu texts, %.1f -> %.1f letters\n", c, a / (double)c, b / (double)c); }
  puts(fails ? "FAILED" : "all passed"); return fails;
}
