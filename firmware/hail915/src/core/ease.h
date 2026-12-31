// Sending at full power pulls a weak or cold battery down, and when the average over about half a second falls too low, the board switches itself off.
// This watches the battery while the radio sends and takes power back before that happens. A minute later it tries a little more again.
#pragma once
#include <stdint.h>
struct Ease {
  static constexpr int TOP = 17, STEP = 4, LEAST = 2;                  // dBm from the radio chip
  int low; int most = TOP; uint32_t at = 0, easedAt = 0; float load = 0; int times = 0;
  explicit Ease(int lowMv) : low(lowMv) {}                             // lowMv: a bit above where the board gives up
  bool due(uint32_t now) const { return !load || now - at >= 10; }     // time for another look
  // While sending, about every 10 ms. mv: the battery now. drive: what is asked for. True: the power has to change now
  bool sending(uint32_t now, float mv, int drive) {
    load = load ? load + (mv - load) * .08f : mv; at = now;            // follows within 0.12 s, four times as fast as the board
    if (load >= low || (easedAt && now - easedAt < 200)) return false;
    int d = drive < most ? drive : most; if (d <= LEAST) return false;
    most = d - STEP < LEAST ? LEAST : d - STEP; easedAt = now ? now : 1; times++; return true;
  }
  void quiet(uint32_t now) { load = 0; if (most < TOP && now - easedAt >= 60000) { most += STEP; if (most > TOP) most = TOP; easedAt = now ? now : 1; } }
  int of(int drive) const { return drive < most ? drive : most; }
};
