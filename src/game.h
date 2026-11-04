#ifndef PACMAN_GAME_H
#define PACMAN_GAME_H

#include "app.h"
#include "save.h"

typedef enum {
    LEVEL_LOST,      // Out of lives
    LEVEL_WON,       // All the food eaten
    LEVEL_ABANDONED, // Left from the pause menu, or the window was closed
} LevelResult;

// Play one level (0 based). score carries over from level to level.
// Updates the mode's high score in app->progress.
LevelResult game_play_level(App *app, GameMode mode, int level, int *score);

#endif
