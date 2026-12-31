// Receives map tiles from the phone app over Wi-Fi. It only sees bytes, so a test can feed it too.
// The phone first sends the 8 letters it got over Bluetooth. The answer is 'H', version 1, free megabytes 4.
// Then any number of orders, each answered with one byte: 1 done, 2 could not be written, 0 damaged.
//   1 tile:    zoom 1, x 4, y 4, length 4, CRC-32 4, packed tile
//   2 remove:  zoom 1, x 4, y 4
//   3 the end
// Packed: a byte below 128 = that many + 1 bytes follow as they are. From 128 on: ((byte & 127) << 8 | next byte) + 4 times the byte after it.
#pragma once
#include <stdint.h>
#include <string.h>
namespace maps {
constexpr uint32_t TILE = 512 + 256 * 256, MAX_PACKED = TILE + TILE / 128 + 16; constexpr uint16_t PORT = 9151; constexpr int KEY = 8, MAX_ZOOM = 17;
struct Store { virtual bool save(int z, uint32_t x, uint32_t y, const uint8_t* tile) = 0; virtual void remove(int z, uint32_t x, uint32_t y) = 0; virtual uint32_t freeMB() = 0; virtual ~Store() {} };
inline uint32_t crc(const uint8_t* p, size_t n) { uint32_t c = ~0u; static uint32_t t[256]; if (!t[1]) for (uint32_t i = 0; i < 256; i++) { uint32_t k = i; for (int j = 0; j < 8; j++) k = k & 1 ? k >> 1 ^ 0xEDB88320u : k >> 1; t[i] = k; } while (n--) c = t[(c ^ *p++) & 255] ^ c >> 8; return ~c; }
inline bool unpack(const uint8_t* p, size_t n, uint8_t* o) {
  size_t i = 0, k = 0; while (i < n) { uint8_t c = p[i++]; if (c < 128) { size_t l = c + 1; if (i + l > n || k + l > TILE) return false; memcpy(o + k, p + i, l); i += l; k += l; } else { if (i + 2 > n) return false; size_t l = ((c & 127) << 8 | p[i]) + 4; if (k + l > TILE) return false; memset(o + k, p[i + 1], l); i += 2; k += l; } }
  return k == TILE;
}
class Receiver {
 public:
  explicit Receiver(Store& s) : store(s) {}
  void memory(uint8_t* packed, uint8_t* tile) { in = packed; out = tile; }      // MAX_PACKED and TILE bytes
  void open(const char* key_) { memcpy(key, key_, KEY); n = 0; hello = ended = broken = false; replies = 0; tiles = 0; }
  size_t room() const { return broken || ended || replies > (int)sizeof reply - 8 ? 0 : want() - n; }           // how much feed takes at most
  void feed(const uint8_t* p, size_t k) { memcpy(at() + n, p, k); n += k; if (n == want()) step(); }
  uint8_t* at() { return in; }
  size_t take(uint8_t* o) { size_t k = replies; memcpy(o, reply, k); replies = 0; return k; }                      // up to 64 bytes for the phone
  bool broken = false, ended = false; uint32_t tiles = 0;
 private:
  Store& store; uint8_t* in = nullptr; uint8_t* out = nullptr; char key[KEY]; size_t n = 0; bool hello = false; uint8_t reply[64]; int replies = 0; uint32_t body = 0; uint8_t head[18];
  static uint32_t g32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
  size_t want() const { return !hello ? KEY : body ? body : !n ? 1 : in[0] == 1 ? 18 : in[0] == 2 ? 10 : 1; }
  void step() {
    if (!hello) { uint8_t bad = 0; for (int i = 0; i < KEY; i++) bad |= in[i] ^ key[i]; n = 0; if (bad) { broken = true; return; } hello = true; uint32_t f = store.freeMB(); uint8_t r[6] = {'H', 1, (uint8_t)f, (uint8_t)(f >> 8), (uint8_t)(f >> 16), (uint8_t)(f >> 24)}; memcpy(reply + replies, r, 6); replies += 6; return; }
    if (body) { bool good = crc(in, body) == g32(head + 14) && unpack(in, body, out); reply[replies++] = !good ? 0 : store.save(head[1], g32(head + 2), g32(head + 6), out) ? 1 : 2; tiles += reply[replies - 1] == 1; body = 0; n = 0; return; }
    uint8_t t = in[0]; if (t < 1 || t > 3) { broken = true; return; } if (n < want()) return;
    if (t == 3) { ended = true; reply[replies++] = 1; n = 0; return; }
    if (in[1] > MAX_ZOOM || g32(in + 2) >> in[1] || g32(in + 6) >> in[1]) { broken = true; return; }
    if (t == 2) { store.remove(in[1], g32(in + 2), g32(in + 6)); reply[replies++] = 1; n = 0; return; }
    memcpy(head, in, 18); body = g32(in + 10); n = 0; if (body < 3 || body > MAX_PACKED) broken = true;
  }
};
}
