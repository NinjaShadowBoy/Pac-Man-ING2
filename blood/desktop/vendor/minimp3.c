/* minimp3, unchanged from https://github.com/lieff/minimp3 (43ca0d8b, public domain: CC0). */
#define MINIMP3_ONLY_MP3
#define MINIMP3_FLOAT_OUTPUT
#define MINIMP3_IMPLEMENTATION
#include "minimp3.h"

/* What desktop/mp3.blood counts on. */
_Static_assert(sizeof(mp3dec_t) <= 1700 * sizeof(int), "the decoder's state outgrew its room");
_Static_assert(_Alignof(mp3dec_t) <= _Alignof(int), "the decoder's state is misaligned");
