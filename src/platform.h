#ifndef PACMAN_PLATFORM_H
#define PACMAN_PLATFORM_H

#include <stdbool.h>

// Make the game folder the working directory, so the relative paths to
// images, fonts and sounds work. Tries the current directory, the
// executable's directory and its parent (for builds in build/).
// probeFile is a file that only exists in the game folder.
bool platform_enter_game_dir(const char *probeFile);

// Path of a file of the game folder, looked for in the same places as
// platform_enter_game_dir. NULL if not found. Free it with SDL_free().
char *platform_find_game_file(const char *path);

// Folder for the save files, ending with a path separator: the folder named
// by the SAVE_DIR_ENV environment variable if set (created if missing), else
// the user's folder from SDL_GetPrefPath. NULL on failure. Free it with
// SDL_free().
char *platform_save_dir(void);

#endif
