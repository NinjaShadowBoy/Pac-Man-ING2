#ifndef PACMAN_PLATFORM_H
#define PACMAN_PLATFORM_H

#include <stdbool.h>

// Make the game folder the working directory, so the relative paths to
// images, fonts, sounds and data work. Tries the current directory, the
// executable's directory and its parent (for builds in build/).
// probeFile is a file that only exists in the game folder.
bool platform_enter_game_dir(const char *probeFile);

#endif
