// The game's main.c with main() renamed, so the smoke test can call it.
// SDL.h may define main as SDL_main: include it first, then rename.
#include <SDL.h>

#undef main
#define main pacman_main
#include "../src/main.c"
