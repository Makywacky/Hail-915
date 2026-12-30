// The mathematics behind the encryption, small and without tables that depend on the machine: SHA-256, AES-256, CMAC and X25519.
// test/secret_test.py compares all of it with a well-known library.
#pragma once
#include <stdint.h>
#include <stddef.h>
namespace secret {
struct Sha { uint32_t h[8]; uint8_t b[64]; uint64_t n; Sha(); Sha& add(const void* p, size_t n); void end(uint8_t out[32]); private: void block(const uint8_t* p); };
struct Aes { uint8_t k[240]; explicit Aes(const uint8_t key[32]); void block(uint8_t s[16]) const; };
void cmac(const uint8_t key[32], const uint8_t* head16, const uint8_t* p, size_t n, uint8_t out[16]);     // over 16 bytes head, then p
void stream(const uint8_t key[32], const uint8_t start[12], uint8_t* p, size_t n);                        // counter mode, both ways
void x25519(uint8_t out[32], const uint8_t scalar[32], const uint8_t point[32]);
void publicKey(uint8_t out[32], const uint8_t scalar[32]);
bool same(const uint8_t* a, const uint8_t* b, size_t n);                                                  // takes equally long for every answer
}
