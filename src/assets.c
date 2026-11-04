#include "assets.h"

#include <SDL_image.h>

#include "resources.h"

static SDL_Texture *load_texture(SDL_Renderer *renderer, const char *path) {
    SDL_RWops *file = resource_open(path);
    SDL_Texture *texture = file != NULL ? IMG_LoadTexture_RW(renderer, file, 1) : NULL;
    if (texture == NULL) {
        SDL_Log("Cannot load image %s: %s", path, IMG_GetError());
    }
    return texture;
}

bool assets_load(Assets *assets, SDL_Renderer *renderer) {
    SDL_zerop(assets);
    bool ok = true;
    char path[64];

    for (int f = 0; f < PAC_FRAMES; f++) {
        SDL_snprintf(path, sizeof path, "images/Pac%d.png", f);
        ok = (assets->pacFrames[f] = load_texture(renderer, path)) != NULL && ok;
    }
    for (int skin = 0; skin <= GHOST_SKINS; skin++) {
        for (int f = 0; f < GHOST_FRAMES; f++) {
            SDL_snprintf(path, sizeof path, "images/Ghost%d%d.png", skin, f);
            ok = (assets->ghostFrames[skin][f] = load_texture(renderer, path)) != NULL && ok;
        }
    }
    ok = (assets->ghostEye = load_texture(renderer, "images/eye.png")) != NULL && ok;
    ok = (assets->food = load_texture(renderer, "images/food.png")) != NULL && ok;
    ok = (assets->bonus = load_texture(renderer, "images/bonus.png")) != NULL && ok;

    if (!ok) {
        assets_free(assets);
    }
    return ok;
}

static void destroy(SDL_Texture **texture) {
    if (*texture != NULL) {
        SDL_DestroyTexture(*texture);
        *texture = NULL;
    }
}

void assets_free(Assets *assets) {
    for (int f = 0; f < PAC_FRAMES; f++) {
        destroy(&assets->pacFrames[f]);
    }
    for (int skin = 0; skin <= GHOST_SKINS; skin++) {
        for (int f = 0; f < GHOST_FRAMES; f++) {
            destroy(&assets->ghostFrames[skin][f]);
        }
    }
    destroy(&assets->ghostEye);
    destroy(&assets->food);
    destroy(&assets->bonus);
}
