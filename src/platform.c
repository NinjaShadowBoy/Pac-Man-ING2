#define _POSIX_C_SOURCE 200809L

#include "platform.h"

#include <SDL.h>

#include "config.h"

#ifdef _WIN32
#include <direct.h>
#include <wchar.h>
#else
#include <sys/stat.h>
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

#ifdef _WIN32
// The path is UTF-8; Windows needs UTF-16 for non ASCII folder names
static wchar_t *widen(const char *utf8Path) {
    return (wchar_t *)SDL_iconv_string("UTF-16LE", "UTF-8", utf8Path, SDL_strlen(utf8Path) + 1);
}
#endif

static bool change_dir(const char *utf8Path) {
#ifdef _WIN32
    wchar_t *widePath = widen(utf8Path);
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

// Create a folder. Succeeds if it already exists
static void make_dir(const char *utf8Path) {
#ifdef _WIN32
    wchar_t *widePath = widen(utf8Path);
    if (widePath != NULL) {
        _wmkdir(widePath);
        SDL_free(widePath);
    }
#else
    mkdir(utf8Path, 0755);
#endif
}

// Folders that may be the game folder, as prefixes of relative paths
static const char *const GAME_DIR_SUFFIXES[] = {"", "../"};

bool platform_enter_game_dir(const char *probeFile) {
    if (file_exists(probeFile)) {
        return true;
    }
    char *base = SDL_GetBasePath(); // Ends with a path separator
    if (base == NULL) {
        return false;
    }
    bool found = false;
    for (size_t k = 0; k < SDL_arraysize(GAME_DIR_SUFFIXES) && !found; k++) {
        char *dir = NULL;
        if (SDL_asprintf(&dir, "%s%s", base, GAME_DIR_SUFFIXES[k]) < 0) {
            break;
        }
        found = change_dir(dir) && file_exists(probeFile);
        SDL_free(dir);
    }
    SDL_free(base);
    return found;
}

char *platform_find_game_file(const char *path) {
    if (file_exists(path)) {
        return SDL_strdup(path);
    }
    char *base = SDL_GetBasePath();
    if (base == NULL) {
        return NULL;
    }
    char *found = NULL;
    for (size_t k = 0; k < SDL_arraysize(GAME_DIR_SUFFIXES) && found == NULL; k++) {
        char *candidate = NULL;
        if (SDL_asprintf(&candidate, "%s%s%s", base, GAME_DIR_SUFFIXES[k], path) < 0) {
            break;
        }
        if (file_exists(candidate)) {
            found = candidate;
        } else {
            SDL_free(candidate);
        }
    }
    SDL_free(base);
    return found;
}

char *platform_save_dir(void) {
    const char *dir = SDL_getenv(SAVE_DIR_ENV);
    if (dir == NULL || dir[0] == '\0') {
        return SDL_GetPrefPath(SAVE_ORG, SAVE_APP);
    }
    make_dir(dir);
    size_t len = SDL_strlen(dir);
    bool hasSeparator = dir[len - 1] == '/' || dir[len - 1] == '\\';
    char *result = NULL;
    if (SDL_asprintf(&result, "%s%s", dir, hasSeparator ? "" : "/") < 0) {
        return NULL;
    }
    return result;
}
