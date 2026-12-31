// Live speech, both ends: Outgoing keeps recorded frames until they are sent, Incoming puts received frames back in order and in time.
#pragma once
#include <string.h>
#include "speech.h"
// The moment something happened, where 0 means never. Never a moment ahead of now: "now - that" would then be a huge number.
static inline uint32_t mark(uint32_t now) { return now ? now : 1; }
namespace msg {
using speech::Quality; using speech::FARQ; using speech::CLEARQ;
constexpr int FAR_FRAMES = 17, CLEAR_FRAMES = 5, CLEAR_PACKETS = 5;      // FAR: one packet a second with 1.36 s of speech. CLEAR: five with 0.3 s each, and one that can replace any lost one
struct Outgoing {
  struct F { uint16_t at; uint8_t q, d[45]; }; static constexpr int SIZE = 512; F f[SIZE]; int first = 0, n = 0; uint16_t clock = 0; uint32_t lost = 0;
  void clear() { first = n = 0; clock = 0; lost = 0; }
  void add(Quality q, const uint8_t* d) { if (n == SIZE) { first = (first + 1) % SIZE; n--; lost++; } F& x = f[(first + n++) % SIZE]; x.at = clock; x.q = q; memcpy(x.d, d, speech::BYTES[q]); clock += speech::UNITS[q]; }
  F& at(int i) { return f[(first + i) % SIZE]; }
  int same() const { int k = 0; while (k < n && f[(first + k) % SIZE].q == f[first].q) k++; return k; }   // how many in a row have the first one's quality
  void drop(int k) { first = (first + k) % SIZE; n -= k; }
};
// The speaker asks next() for a frame whenever it needs one.
struct Incoming {
  struct F { bool used; uint16_t at; uint8_t q, d[45]; }; static constexpr int SIZE = 192; F f[SIZE]; bool on = false, ended = false, playing = false; uint16_t cur = 0; uint32_t since = 0, dryAt = 0, waits = 0, gaps = 0, played = 0; Quality last = FARQ; bool waiting = false;
  static constexpr uint32_t HOLD_MS = 900;                               // saved up before it starts, because nothing comes in every fifth second
  void start() { memset(f, 0, sizeof f); on = true; ended = playing = waiting = false; cur = 0; since = 0; waits = gaps = played = 0; }
  void add(uint32_t now, Quality q, uint16_t at, const uint8_t* d) {
    if (!on || (playing && (int16_t)(at - cur) < 0)) return; F* to = nullptr; for (F& x : f) { if (x.used && x.at == at) return; if (!x.used && !to) to = &x; } if (!to) return;
    if (!since) since = mark(now); to->used = true; to->at = at; to->q = q; memcpy(to->d, d, speech::BYTES[q]);
  }
  enum Got { NOTHING, SOUND, LOST, DONE };
  Got next(uint32_t now, Quality& q, uint8_t* d) {
    if (!on) return DONE; F* best = nullptr; for (F& x : f) if (x.used && (!best || (int16_t)(best->at - x.at) > 0)) best = &x;
    if (!best) { if (ended) { on = playing = false; return DONE; } if (playing && !waiting) { waiting = true; waits++; since = 0; dryAt = now; } return NOTHING; }
    if (!playing || waiting) { if (!ended && now - since < (playing ? HOLD_MS / 3 : HOLD_MS)) return NOTHING; if (!playing) cur = best->at; else { int gap = (int16_t)(best->at - cur), slept = (now - dryAt) / 20; if (gap > 0) cur += gap < slept ? gap : slept; } playing = true; waiting = false; }      // the silence while waiting counts for what was lost
    int gap = (int16_t)(best->at - cur);
    if (gap > 0) { q = last; gaps++; if (gap < speech::UNITS[q] || gap > 250) { cur = best->at; } else { cur += speech::UNITS[q]; return LOST; } }
    q = last = Quality(best->q); memcpy(d, best->d, speech::BYTES[q]); best->used = false; cur = best->at + speech::UNITS[q]; played += speech::UNITS[q]; return SOUND;
  }
};
}
