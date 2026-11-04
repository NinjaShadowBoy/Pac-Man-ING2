#define _POSIX_C_SOURCE 200809L

#include "platform.h"

#include <SDL.h>

#ifdef _WIN32
#include <direct.h>
#include <wchar.h>
#else
#include <unistd.h>
#endif

static bool file_exists(const char *path) {
    SDL_RWops *file = SDL_RWFromFile(path, "rb");
    if (file == NULL) {
        return false;
    }
    SDL_RWclose(file);
    return true;
}

static bool change_dir(const char *utf8Path) {
#ifdef _WIN32
    // The path is UTF-8; Windows needs UTF-16 for non ASCII folder names
    wchar_t *widePath = (wchar_t *)SDL_iconv_string("UTF-16LE", "UTF-8", utf8Path, SDL_strlen(utf8Path) + 1);
    if (widePath == NULL) {
        return false;
    }
    bool ok = _wchdir(widePath) == 0;
    SDL_free(widePath);
    return ok;
#else
    return chdir(utf8Path) == 0;
#endif
}

bool platform_enter_game_dir(const char *probeFile) {
    if (file_exists(probeFile)) {
        return true;
    }
    char *base = SDL_GetBasePath(); // Ends with a path separator
    if (base == NULL) {
        return false;
    }
    bool found = false;
    const char *suffixes[] = {"", ".."};
    for (size_t k = 0; k < SDL_arraysize(suffixes) && !found; k++) {
        char *dir = NULL;
        if (SDL_asprintf(&dir, "%s%s", base, suffixes[k]) < 0) {
            break;
        }
        found = change_dir(dir) && file_exists(probeFile);
        SDL_free(dir);
    }
    SDL_free(base);
    return found;
}
