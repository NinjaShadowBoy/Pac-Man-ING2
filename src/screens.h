#ifndef PACMAN_SCREENS_H
#define PACMAN_SCREENS_H

#include <stddef.h>

#include "app.h"

void screen_leaderboard(App *app);
void screen_credits(App *app);
// Count up the score, then the score times the level multiplier
void screen_score_animation(App *app, int score, float multiplier);
// Ask for the player's name. name receives raw text (may be empty)
void screen_name_entry(App *app, char *name, size_t nameSize);
// Sweep the screen with vertical lines from x = from to x = to
void screen_wipe(App *app, int from, int to);

#endif
