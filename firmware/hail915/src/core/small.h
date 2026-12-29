// What the little 128 x 64 test screen shows: the pairing code, or the number, the phone and the last text.
#pragma once
#include <stdio.h>
#include "gfx.h"
#include "node.h"
inline void drawSmall(Gfx& g, const msg::Node& me, int code, bool phone, bool radio, const char* banner = "") {
  const uint16_t w = 0xFFFF; g.unclip(); g.rect(0, 0, 128, 64, 0); char s[40];
  if (code >= 0) { g.text(0, 0, "Pairing code", F13, w); snprintf(s, sizeof s, "%03d %03d", code / 1000, code % 1000); g.text((128 - widthOf(s, B22)) / 2, 26, s, B22, w); return; }
  if (*banner) { g.text(0, 24, banner, F13, w, 128); return; }
  char n[12]; msg::numberText(me.number, n); g.text(0, 0, n, B16, w); g.text(0, 20, phone ? "Phone connected" : "No phone", F13, w);
  if (me.nMessages) { const msg::Message& m = me.messages[me.nMessages - 1]; g.text(0, 40, m.shown(), F16, w, 128); } else g.text(0, 42, radio ? "No texts yet" : "No radio found", F13, w);
}
