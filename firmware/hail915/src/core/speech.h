// Turns speech into very little data and back. 8000 samples a second, one channel.
// FAR sound: Codec2, 1300 bit/s, robotic. CLEAR sound: Opus, 6000 bit/s, close to a phone call.
#pragma once
#include <stdint.h>
#include <stddef.h>
namespace speech {
constexpr int RATE = 8000, UNIT = 160;                                   // times on the air count in units of 20 ms
enum Quality : uint8_t { FARQ = 0, CLEARQ = 1 };
constexpr int UNITS[2] = {4, 3}, SAMPLES[2] = {640, 480}, BYTES[2] = {13, 45};   // one frame: 80 or 60 ms
struct Coder {
  bool begin();                                                          // false: no memory
  void encode(Quality q, const int16_t* in, uint8_t* out);               // SAMPLES[q] in, BYTES[q] out
  void decode(Quality q, const uint8_t* in, int16_t* out);               // in = nullptr: a lost frame, bridged with a fading guess
  void fresh();                                                          // before a new recording
 private:
  void* c2 = nullptr; void* enc = nullptr; void* dec = nullptr; uint8_t last[13] = {0}; int lost = 0; Quality now = FARQ; bool any = false;
};
}
