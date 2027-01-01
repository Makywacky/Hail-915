// How the Hail looks: themes, colours, letters and what makes it easier to use. Kept in a file of its own, so it never gets in the way of friends and messages.
#pragma once
#include <stdint.h>
#include <string.h>
#include "gfx.h"
struct Theme { const char* name; bool dark; uint32_t bg, card, card2, ink, dim, hot, onhot, good, bad, mine; };
constexpr Theme THEMES[] = {
  {"Ember", true, 0x121514, 0x1F2423, 0x2D3432, 0xF2F4F1, 0xA3ADA8, 0xFF8348, 0x1E0D04, 0x5BD18B, 0xFF6B62, 0x1D5A46},
  {"Midnight", true, 0x0B1220, 0x162136, 0x243250, 0xEAF0FF, 0x9FAECD, 0x5AA9FF, 0x04142B, 0x56D39A, 0xFF7A7A, 0x1E4480},
  {"Forest", true, 0x0E1911, 0x19281D, 0x283C2D, 0xEDF5EC, 0xA0B6A4, 0xB2DC55, 0x142004, 0x5BD18B, 0xFF8070, 0x2B5C38},
  {"Red night", true, 0x000000, 0x1C0504, 0x340A08, 0xFF6A58, 0xD04838, 0xFF4030, 0x180000, 0xFF9060, 0xFF4030, 0x4E110C},      // keeps your eyes used to the dark
  {"Daylight", false, 0xF6F7F4, 0xE7EBE5, 0xD5DCD3, 0x17201B, 0x4F5A54, 0xC2480C, 0xFFFFFF, 0x137A40, 0xBE2A22, 0xBFE5D0},
  {"Paper", false, 0xF5EDDC, 0xE9DDC4, 0xDCCBAA, 0x2E2417, 0x66563F, 0xA2431A, 0xFFFFFF, 0x37703A, 0xAE231B, 0xDCE0B0},
  {"Clear dark", true, 0x000000, 0x1C1C1C, 0x383838, 0xFFFFFF, 0xE4E4E4, 0xFFD400, 0x000000, 0x6CFF9B, 0xFF9A9A, 0x00503C},
  {"Clear light", false, 0xFFFFFF, 0xEAEAEA, 0xD2D2D2, 0x000000, 0x2C2C2C, 0x0038B0, 0xFFFFFF, 0x005C20, 0xA80000, 0xBFE0FF}};
constexpr int NTHEMES = 8, NIGHT = 3, STRONGDARK = 6, STRONGLIGHT = 7;
struct Accent { const char* name; uint32_t dark, light; };            // on a dark theme and on a light one
constexpr Accent ACCENTS[] = {{"Theme's own", 0, 0}, {"Orange", 0xFF8348, 0xB8420A}, {"Yellow", 0xFFC83D, 0x7A5800}, {"Green", 0x6FDC7F, 0x1A7431}, {"Teal", 0x4FD6C8, 0x0A6E68}, {"Blue", 0x5AA9FF, 0x1458B8}, {"Purple", 0xBFA0FF, 0x6A3CC0}, {"Pink", 0xFF8CBE, 0xB0286A}, {"Red", 0xFF7A70, 0xB8251E}, {"Grey", 0xD0D6D2, 0x47504B}};
constexpr int NACCENTS = 10;
constexpr int STAYS[] = {30, 60, 180, 600};                           // seconds without a touch until the screen goes dark
struct Look {
  static constexpr uint32_t MAGIC = 0x316B6F4C;
  uint32_t magic = MAGIC;
  uint8_t theme = 0, other = 4;               // other: where the dark and light button goes
  uint8_t accent = 0, family = 0, size = 0, bold = 0;      // size: 0 normal, 1 large, 2 largest
  uint8_t shape = 0;                          // 0 soft, 1 round, 2 square
  uint8_t calm = 0, bigKeys = 0, keyBuzz = 0; // calm: no moving pictures
  uint8_t stay = 1, light = 85, quiet = 0, before = 0, noWords = 0, noTrail = 0;     // light: 5 to 100. quiet: no sound and no buzzing. before: the theme before strong contrast. noWords: no words over the keyboard. noTrail: 1 do not keep the way walked, 2 keep it all the time, without standby
  uint8_t zone = 0, summer = 0, hours24 = 0, dusk = 0, night = 0;     // see sun.h. summer: 0 by the rule, 1 always, 2 never. dusk: dark after sunset. night: what it was last, 1 day, 2 night
  uint8_t once = 0;                           // 1: buzz only once for a text, not again a minute later
  uint8_t power = 0;                          // how strongly the radio sends: 0 low, for trying out on a table, 1 middle, 2 full
  uint8_t noLift = 0;                         // 1: the screen stays dark when you pick the Hail up
  uint8_t turnMap = 0;                        // 1: the map turns with you, 0: north is up
  uint8_t noFindSound = 0, noFindBuzz = 0;    // 1: no beeps, no buzzing while looking for a friend
  uint8_t spare[1] = {0};
  int drive() const { return power == 2 ? 17 : power ? 10 : 2; }      // what the radio chip gives to the amplifier behind it, in dBm. How much that makes of it has to be measured
  bool sane() const { return magic == MAGIC && theme < NTHEMES && other < NTHEMES && accent < NACCENTS && family < 4 && size < 3 && shape < 3 && stay < 4 && summer < 3 && noTrail < 3 && once < 2 && power < 3 && noLift < 2 && turnMap < 2 && noFindSound < 2 && noFindBuzz < 2 && light >= 5 && light <= 100; }
  int pwm() const { return 3 + light * light * 252 / 10000; }         // the eye sees steps, not amounts
};
static_assert(sizeof(Look) == 32, "saved as it is");
inline uint32_t accentOf(const Look& l) { const Theme& t = THEMES[l.theme]; return !l.accent || l.theme == NIGHT ? t.hot : t.dark ? ACCENTS[l.accent].dark : ACCENTS[l.accent].light; }
inline uint32_t onAccent(const Look& l) { const Theme& t = THEMES[l.theme]; return !l.accent || l.theme == NIGHT ? t.onhot : t.dark ? 0x101010 : 0xFFFFFF; }
