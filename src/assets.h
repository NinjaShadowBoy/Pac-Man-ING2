#ifndef PACMAN_ASSETS_H
#define PACMAN_ASSETS_H

#include <SDL.h>
#include <stdbool.h>

#define PAC_FRAMES 9
#define GHOST_SKINS 5      // images/Ghost0x.png to Ghost4x.png
#define GHOST_FRIGHT_SKIN 5 // images/Ghost5x.png, the frightened ghost
#define GHOST_FRAMES 4

// Character and food textures. Loaded once at startup and shared by every
// level, so levels never load or free textures themselves.
typedef struct {
    SDL_Texture *pacFrames[PAC_FRAMES];
    SDL_Texture *ghostFrames[GHOST_SKINS + 1][GHOST_FRAMES];
    SDL_Texture *ghostEye;
    SDL_Texture *food;
    SDL_Texture *bonus;
} Assets;

// Returns false (and frees what was loaded) if any image is missing
bool assets_load(Assets *assets, SDL_Renderer *renderer);
void assets_free(Assets *assets);

#endif
