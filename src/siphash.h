#ifndef PACMAN_SIPHASH_H
#define PACMAN_SIPHASH_H

// SipHash-2-4, a keyed hash with a 64-bit result. Used to sign the save files.
// This module does not depend on SDL.

#include <stddef.h>
#include <stdint.h>

#define SIPHASH_KEY_SIZE 16

uint64_t siphash24(const uint8_t key[SIPHASH_KEY_SIZE], const void *data, size_t size);

#endif
