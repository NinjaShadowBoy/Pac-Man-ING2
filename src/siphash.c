#include "siphash.h"

// Reference algorithm: https://github.com/veorq/SipHash

static uint64_t rotl(uint64_t x, int b) {
    return (x << b) | (x >> (64 - b));
}

static uint64_t read_le64(const uint8_t *p) {
    uint64_t v = 0;
    for (int k = 7; k >= 0; k--) {
        v = (v << 8) | p[k];
    }
    return v;
}

#define SIPROUND                                                                         \
    do {                                                                                 \
        v0 += v1; v1 = rotl(v1, 13); v1 ^= v0; v0 = rotl(v0, 32);                        \
        v2 += v3; v3 = rotl(v3, 16); v3 ^= v2;                                           \
        v0 += v3; v3 = rotl(v3, 21); v3 ^= v0;                                           \
        v2 += v1; v1 = rotl(v1, 17); v1 ^= v2; v2 = rotl(v2, 32);                        \
    } while (0)

uint64_t siphash24(const uint8_t key[SIPHASH_KEY_SIZE], const void *data, size_t size) {
    const uint8_t *in = data;
    uint64_t k0 = read_le64(key);
    uint64_t k1 = read_le64(key + 8);
    uint64_t v0 = 0x736f6d6570736575ULL ^ k0;
    uint64_t v1 = 0x646f72616e646f6dULL ^ k1;
    uint64_t v2 = 0x6c7967656e657261ULL ^ k0;
    uint64_t v3 = 0x7465646279746573ULL ^ k1;

    size_t whole = size - size % 8;
    for (size_t i = 0; i < whole; i += 8) {
        uint64_t m = read_le64(in + i);
        v3 ^= m;
        SIPROUND;
        SIPROUND;
        v0 ^= m;
    }

    // Last block: the remaining bytes, and the length in the top byte
    uint64_t b = (uint64_t)size << 56;
    for (size_t i = 0; i < size % 8; i++) {
        b |= (uint64_t)in[whole + i] << (8 * i);
    }
    v3 ^= b;
    SIPROUND;
    SIPROUND;
    v0 ^= b;

    v2 ^= 0xff;
    SIPROUND;
    SIPROUND;
    SIPROUND;
    SIPROUND;
    return v0 ^ v1 ^ v2 ^ v3;
}
