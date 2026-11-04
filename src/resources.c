#include "resources.h"

#ifdef PACMAN_EMBED_ASSETS

extern const EmbeddedAsset embeddedAssets[];
extern const int numEmbeddedAssets;

bool resources_embedded(void) {
    return true;
}

SDL_RWops *resource_open(const char *path) {
    for (int k = 0; k < numEmbeddedAssets; k++) {
        const EmbeddedAsset *asset = &embeddedAssets[k];
        if (SDL_strcmp(asset->path, path) == 0) {
            return SDL_RWFromConstMem(asset->start, (int)(asset->end - asset->start));
        }
    }
    SDL_SetError("%s is not built into the game", path);
    return NULL;
}

#else

bool resources_embedded(void) {
    return false;
}

SDL_RWops *resource_open(const char *path) {
    return SDL_RWFromFile(path, "rb");
}

#endif
