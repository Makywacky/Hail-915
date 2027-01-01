// Finding a friend: from far the two GPS positions and the compass show the way. Close by GPS is off by more than the way that is left, so there the strength of the radio takes over.
// The beeps come faster and higher the closer you are, as with the finders for lost model aircraft: every 1.2 s far away, ten a second beside it.
// Turning round slowly shows where the signal comes from: your body is in the way when the friend is behind you.
#pragma once
#include <math.h>
#include <stdint.h>
struct Finder {
  static constexpr float RAD = .0174532925f; enum By : uint8_t { NOWHERE, GPS, RADIO };
  uint32_t heardAt = 0, placeAt = 0, turnAt = 0, trendAt = 0, beepAt = 0; bool heard_ = false, place_ = false, beeped = false; float level = 0, metres = 0, bearing = 0, near = 0, was = 0; int trend = 0, answers = 0;      // near: 0 far away, 1 beside it. trend: 1 closer than a moment ago, -1 further
  float s[9] = {0}; uint32_t seen[12] = {0};               // how strong it was in which direction we looked
  void clear() { *this = Finder(); }
  // An answer came in, this strong. soft: the friend was asked to answer with little power, so that it does not drown everything close by. facing: where we looked, or below 0
  void heard(uint32_t now, float dbm, bool soft, float facing) {
    dbm -= soft ? 0 : 12; level = heard_ && now - heardAt < 15000 ? level + (dbm - level) * .4f : dbm; float q = expf(-(float)(heard_ ? now - turnAt : 0) / 20000); turnAt = now; heard_ = true; heardAt = now; answers++; if (facing < 0) return;
    float c = cosf(facing * RAD), d = sinf(facing * RAD), add[9] = {1, c, d, c * c, c * d, d * d, dbm, dbm * c, dbm * d}; for (int i = 0; i < 9; i++) s[i] = s[i] * q + add[i]; seen[(int)(facing / 30) % 12] = now ? now : 1;
  }
  void place(uint32_t now, float m, float b) { place_ = true; placeAt = now; metres = m; bearing = b; }
  bool placed(uint32_t now) const { return place_ && now - placeAt < 45000; } bool answered(uint32_t now) const { return heard_ && now - heardAt < 12000; }
  // The direction the signal was strongest in: needs answers from most of a turn
  bool strongest(uint32_t now, float& way) const {
    int n = 0; for (uint32_t t : seen) n += t && now - t < 40000; if (n < 7 || s[0] < 5) return false; double a[3][4] = {{s[0], s[1], s[2], s[6]}, {s[1], s[3] + .3, s[4], s[7]}, {s[2], s[4], s[5] + .3, s[8]}};
    for (int i = 0; i < 3; i++) { if (fabs(a[i][i]) < 1e-6) return false; for (int k = 0; k < 3; k++) if (k != i) { double f = a[k][i] / a[i][i]; for (int j = i; j < 4; j++) a[k][j] -= f * a[i][j]; } } float c = a[1][3] / a[1][1], d = a[2][3] / a[2][2]; if (c * c + d * d < 2.5f * 2.5f) return false;
    way = atan2f(d, c) / RAD; if (way < 0) way += 360; return true;
  }
  // Where to go, as degrees from north
  By way(uint32_t now, float& b) const { bool g = placed(now); if (g && metres > 25) { b = bearing; return GPS; } if (strongest(now, b)) return RADIO; if (g && metres > 12) { b = bearing; return GPS; } return NOWHERE; }
  static float unit(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
  // a few times a second. Returns whether there is anything to go by
  bool tick(uint32_t now) {
    bool r = answered(now), g = placed(now); if (!r && !g) { near = 0; trend = 0; return false; } float a = unit((level + 120) / 75), b = unit(1 - logf((metres < 8 ? 8 : metres) / 8) / logf(3000 / 8.f)) * .8f, w = !g ? 0 : !r ? 1 : unit((metres - 15) / 30); near = w * b + (1 - w) * (g && r ? .5f + .5f * a : a);
    if (now - trendAt > 6000) { trend = trendAt ? near > was + .025f ? 1 : near < was - .025f ? -1 : 0 : 0; was = near; trendAt = now; } return true;
  }
  uint32_t every() const { return (uint32_t)(1200 * powf(100 / 1200.f, near)); } int hz() const { return (int)(700 * powf(2400 / 700.f, near)); } int ms() const { uint32_t e = every(); return e < 180 ? 45 : e < 400 ? 60 : 80; }
  bool beep(uint32_t now) { if (beeped && now - beepAt < every()) return false; beeped = true; beepAt = now; return true; }
};
