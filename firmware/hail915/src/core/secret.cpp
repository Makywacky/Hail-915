#include "secret.h"
#include <string.h>
namespace secret {
static const uint32_t K[64] = {0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
static uint32_t ror(uint32_t v, int n) { return v >> n | v << (32 - n); }
Sha::Sha() : n(0) { static const uint32_t s[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19}; memcpy(h, s, sizeof h); }
void Sha::block(const uint8_t* p) {
  uint32_t w[64], v[8]; for (int i = 0; i < 16; i++) w[i] = (uint32_t)p[i * 4] << 24 | p[i * 4 + 1] << 16 | p[i * 4 + 2] << 8 | p[i * 4 + 3];
  for (int i = 16; i < 64; i++) w[i] = w[i - 16] + (ror(w[i - 15], 7) ^ ror(w[i - 15], 18) ^ w[i - 15] >> 3) + w[i - 7] + (ror(w[i - 2], 17) ^ ror(w[i - 2], 19) ^ w[i - 2] >> 10);
  memcpy(v, h, sizeof v);
  for (int i = 0; i < 64; i++) { uint32_t a = v[7] + (ror(v[4], 6) ^ ror(v[4], 11) ^ ror(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K[i] + w[i], b = (ror(v[0], 2) ^ ror(v[0], 13) ^ ror(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2])); memmove(v + 1, v, 28); v[4] += a; v[0] = a + b; }
  for (int i = 0; i < 8; i++) h[i] += v[i];
}
Sha& Sha::add(const void* q, size_t l) { const uint8_t* p = (const uint8_t*)q; while (l--) { b[n++ % 64] = *p++; if (n % 64 == 0) block(b); } return *this; }
void Sha::end(uint8_t* o) { uint64_t bits = n * 8; uint8_t x = 0x80; add(&x, 1); x = 0; while (n % 64 != 56) add(&x, 1); uint8_t l[8]; for (int i = 0; i < 8; i++) l[i] = bits >> (56 - 8 * i); add(l, 8); for (int i = 0; i < 32; i++) o[i] = h[i / 4] >> (24 - i % 4 * 8); }

static uint8_t dbl(uint8_t v) { return v << 1 ^ (0x1b & -(v >> 7)); }
static const uint8_t* box() {
  static uint8_t s[256]; if (!s[0]) { uint8_t p = 1, q = 1; do { p = p ^ dbl(p); q ^= q << 1; q ^= q << 2; q ^= q << 4; if (q & 0x80) q ^= 0x09; s[p] = q ^ (uint8_t)(q << 1 | q >> 7) ^ (uint8_t)(q << 2 | q >> 6) ^ (uint8_t)(q << 3 | q >> 5) ^ (uint8_t)(q << 4 | q >> 4) ^ 0x63; } while (p != 1); s[0] = 0x63; } return s;
}
Aes::Aes(const uint8_t* key) {
  const uint8_t* S = box(); memcpy(k, key, 32); uint8_t r = 1;
  for (int i = 32; i < 240; i += 4) { uint8_t t[4]; memcpy(t, k + i - 4, 4); if (i % 32 == 0) { uint8_t a = t[0]; t[0] = S[t[1]] ^ r; t[1] = S[t[2]]; t[2] = S[t[3]]; t[3] = S[a]; r = dbl(r); } else if (i % 32 == 16) for (uint8_t& x : t) x = S[x]; for (int j = 0; j < 4; j++) k[i + j] = k[i + j - 32] ^ t[j]; }
}
void Aes::block(uint8_t* s) const {
  const uint8_t* S = box(); for (int i = 0; i < 16; i++) s[i] ^= k[i];
  for (int r = 1; r <= 14; r++) { uint8_t t[16]; for (int i = 0; i < 16; i++) t[i] = S[s[(i + 4 * (i % 4)) % 16]];
    if (r < 14) for (int c = 0; c < 16; c += 4) { uint8_t a = t[c] ^ t[c + 1] ^ t[c + 2] ^ t[c + 3], f = t[c]; for (int j = 0; j < 4; j++) { uint8_t nx = j < 3 ? t[c + j + 1] : f; s[c + j] = t[c + j] ^ a ^ dbl(t[c + j] ^ nx); } } else memcpy(s, t, 16);
    for (int i = 0; i < 16; i++) s[i] ^= k[r * 16 + i]; }
}
void cmac(const uint8_t* key, const uint8_t* head, const uint8_t* p, size_t n, uint8_t* o) {
  Aes a(key); uint8_t k1[16] = {0}; a.block(k1); auto twice = [&] { uint8_t c = k1[0] >> 7; for (int i = 0; i < 15; i++) k1[i] = k1[i] << 1 | k1[i + 1] >> 7; k1[15] = k1[15] << 1 ^ (0x87 & -c); }; twice(); bool whole = n % 16 == 0; if (!whole) twice();
  memcpy(o, head, 16); if (n) a.block(o); size_t i = 0; while (n - i > 16) { for (int j = 0; j < 16; j++) o[j] ^= p[i + j]; a.block(o); i += 16; }
  for (size_t j = 0; i + j < n; j++) o[j] ^= p[i + j]; if (!whole) o[n - i] ^= 0x80; for (int j = 0; j < 16; j++) o[j] ^= k1[j]; a.block(o);
}
void stream(const uint8_t* key, const uint8_t* start, uint8_t* p, size_t n) { Aes a(key); uint32_t c = 0; for (size_t i = 0; i < n; i += 16, c++) { uint8_t b[16]; memcpy(b, start, 12); b[12] = c >> 24; b[13] = c >> 16; b[14] = c >> 8; b[15] = c; a.block(b); for (size_t j = i; j < n && j < i + 16; j++) p[j] ^= b[j - i]; } }
bool same(const uint8_t* a, const uint8_t* b, size_t n) { uint8_t d = 0; while (n--) d |= *a++ ^ *b++; return !d; }

// X25519 on numbers of 16 pieces of 16 bits
typedef int64_t gf[16];
static void carry(gf o) { for (int i = 0; i < 16; i++) { int64_t c = o[i] >> 16; o[i] -= c * 65536; if (i < 15) o[i + 1] += c; else o[0] += 38 * c; } }
static void swap(gf p, gf q, int b) { int64_t c = -(int64_t)b; for (int i = 0; i < 16; i++) { int64_t t = c & (p[i] ^ q[i]); p[i] ^= t; q[i] ^= t; } }
static void plus(gf o, const gf a, const gf b) { for (int i = 0; i < 16; i++) o[i] = a[i] + b[i]; }
static void minus(gf o, const gf a, const gf b) { for (int i = 0; i < 16; i++) o[i] = a[i] - b[i]; }
static void mul(gf o, const gf a, const gf b) { int64_t t[31] = {0}; for (int i = 0; i < 16; i++) for (int j = 0; j < 16; j++) t[i + j] += a[i] * b[j]; for (int i = 0; i < 15; i++) t[i] += 38 * t[i + 16]; for (int i = 0; i < 16; i++) o[i] = t[i]; carry(o); carry(o); }
void x25519(uint8_t* out, const uint8_t* scalar, const uint8_t* point) {
  static const gf A24 = {0xDB41, 1}; uint8_t z[32]; memcpy(z, scalar, 32); z[31] = (z[31] & 127) | 64; z[0] &= 248;
  gf x, a, b, c, d, e, f; for (int i = 0; i < 16; i++) { x[i] = point[2 * i] + ((int64_t)point[2 * i + 1] << 8); b[i] = i == 15 ? x[i] & 0x7fff : x[i]; d[i] = a[i] = c[i] = 0; } x[15] &= 0x7fff; a[0] = d[0] = 1;
  for (int i = 254; i >= 0; i--) { int r = z[i >> 3] >> (i & 7) & 1; swap(a, b, r); swap(c, d, r); plus(e, a, c); minus(a, a, c); plus(c, b, d); minus(b, b, d); mul(d, e, e); mul(f, a, a); mul(a, c, a); mul(c, b, e); plus(e, a, c); minus(a, a, c); mul(b, a, a); minus(c, d, f); mul(a, c, A24); plus(a, a, d); mul(c, c, a); mul(a, d, f); mul(d, b, x); mul(b, e, e); swap(a, b, r); swap(c, d, r); }
  gf inv; memcpy(inv, c, sizeof inv); for (int i = 253; i >= 0; i--) { mul(inv, inv, inv); if (i != 2 && i != 4) mul(inv, inv, c); } mul(a, a, inv);
  carry(a); carry(a); carry(a); gf m; for (int k = 0; k < 2; k++) { m[0] = a[0] - 0xffed; for (int i = 1; i < 15; i++) { m[i] = a[i] - 0xffff - (m[i - 1] >> 16 & 1); m[i - 1] &= 0xffff; } m[15] = a[15] - 0x7fff - (m[14] >> 16 & 1); int bad = m[15] >> 16 & 1; m[14] &= 0xffff; swap(a, m, 1 - bad); }
  for (int i = 0; i < 16; i++) { out[2 * i] = a[i]; out[2 * i + 1] = a[i] >> 8; }
}
void publicKey(uint8_t* out, const uint8_t* s) { uint8_t nine[32] = {9}; x25519(out, s, nine); }
}
