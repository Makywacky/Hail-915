// The phone link: frames in both directions, cut into pieces of every size, and nonsense.
#include "../hail915/src/core/phone.h"
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>
using namespace msg; static int fails = 0; static void check(bool ok, const char* s) { printf("  %s  %s\n", ok ? "ok  " : "FAIL", s); fails += !ok; }
static uint32_t now_ = 5000, sd = 7; struct M : Hal { uint32_t ms() override { return now_; } uint32_t rnd() override { sd ^= sd << 13; sd ^= sd >> 17; sd ^= sd << 5; return sd; } };
typedef std::string S; static S u32(uint32_t v) { S s; for (int i = 0; i < 4; i++) s += char(v >> 8 * i); return s; } static S str(S s) { return S(1, char(s.size())) + s; } static S fr(int t, S b) { b = S(1, char(t)) + b; return S{char(b.size()), char(b.size() >> 8)} + b; }
static std::vector<S> read(Phone& p, int ms, size_t piece) { S all; uint8_t b[600]; for (int i = 0; i < ms; i += 10) { now_ += 10; while (size_t n = p.take(b, piece)) all.append((char*)b, n); } std::vector<S> f; size_t at = 0; while (at + 2 <= all.size()) { size_t n = (uint8_t)all[at] | (uint8_t)all[at + 1] << 8; if (at + 2 + n > all.size()) { check(false, "whole frames"); break; } f.push_back(all.substr(at + 2, n)); at += 2 + n; } return f; }
static int count(std::vector<S>& f, int t) { int n = 0; for (S& s : f) n += s[0] == t; return n; }
int main() {
  M h; Node* n = new Node(h); n->begin(1); Phone p(*n, h); auto put = [&](S s) { p.feed((const uint8_t*)s.data(), s.size()); };
  put(fr(P_NAME, str("Early"))); check(!n->ready(), "nothing works before the phone link is open"); p.opened(); put(fr(P_NAME, str("Early"))); check(!n->ready(), "nor before hello"); check(read(p, 2000, 20).empty(), "and nothing is told");
  put(fr(P_HELLO, S(1, 1))); auto f = read(p, 2000, 20); check(count(f, F_INFO) == 1 && count(f, F_CONTACTS) == 1 && count(f, F_SYNCED) == 1, "hello: info, contacts, synced");
  put(fr(P_NAME, str("Zo\xC3\xAB"))); check(S(n->name) == "Zo\xC3\xAB", "name with an accent"); put(fr(P_NAME, str(S(15, 'a') + "\xC3\xAB"))); check(S(n->name) == S(15, 'a'), "a letter is never cut in half");
  Contact* c = n->add(1234567, "Bob"); c->state = FRIENDS; S t(160, 'x'); S msg = fr(P_TEXT, u32(1234567) + str(t)); for (char b : msg) put(S(1, b)); check(n->nMessages == 1 && S(n->messages[0].text) == t, "160 letters, one byte at a time");
  f = read(p, 3000, 17); check(count(f, F_MESSAGE) == 1 && count(f, F_ANSWER) == 3, "the text comes back once"); f = read(p, 3000, 17); check(count(f, F_MESSAGE) == 0, "and only once"); n->messages[0].state = DELIVERED; n->changed++; f = read(p, 3000, 17); check(count(f, F_MESSAGE) == 1, "again when it is delivered");
  for (int i = 0; i < 200; i++) { char s[20]; snprintf(s, 20, "text %d", i); n->sendText(1234567, s); n->messages[n->nMessages - 1].state = DELIVERED; f = read(p, 30, 500); if (count(f, F_MESSAGE) != 1) { check(false, "each new text once"); break; } } check(n->nMessages == MAX_MESSAGES, "memory full"); f = read(p, 3000, 500); check(count(f, F_MESSAGE) == 0, "no text is told twice when old ones go");
  put(fr(P_HELLO, S(1, 1))); f = read(p, 3000, 500); check(count(f, F_MESSAGE) == MAX_MESSAGES, "a new hello tells everything again");
  for (int i = 1; i < 32; i++) { Contact* k = n->add(2000000 + i, "Sixteen letters."); if (k) { k->state = FRIENDS; k->pos.ok = true; } } f = read(p, 3000, 500); bool full = false; for (S& s : f) if (s[0] == F_CONTACTS) full = s[1] == 32 && s.size() > 1300; check(full, "32 contacts fit in one frame");
  f = read(p, 9000, 500); check(f.size() < 3, "quiet when nothing changes"); 
  put(fr(P_TEXT, u32(9999999) + str("hi"))); f = read(p, 100, 500); check(f.size() && f[0] == S({F_ANSWER, P_TEXT, 0}), "a text to nobody is refused"); put(fr(P_TEXT, u32(1234567) + S(1, 50) + "short")); f = read(p, 100, 500); check(f.size() && f[0][2] == 0, "a cut-off frame is refused");
  for (int i = 0; i < 300000; i++) { S s; int k = h.rnd() % 40; for (int j = 0; j < k; j++) s += char(h.rnd()); if (h.rnd() % 3 == 0) put(fr(P_HELLO, S(1, 1))); put(h.rnd() & 1 ? s : fr(1 + h.rnd() % 15, s)); uint8_t b[64]; now_ += 7; p.take(b, 1 + h.rnd() % 64); if (n->nContacts > 25) n->remove(n->contacts[0].number); } check(true, "nonsense does no harm");
  puts(fails ? "FAILED" : "all passed"); return fails;
}
