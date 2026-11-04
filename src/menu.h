#ifndef PACMAN_MENU_H
#define PACMAN_MENU_H

#include <SDL.h>

#include "app.h"
#include "audio.h"

// A menu is a title and a list of options, one of them highlighted.
// The last option always means "leave" (Back or Quit).
typedef struct {
    const char *title;
    const char *const *options;
    int numOptions;
    int fontSize; // Of the options. The title is twice as big
    int indent;   // Of the options, relative to the title
    int x;        // Position of the title
    int y;
    SDL_Color selectedColor; // Of the highlighted option and the title
    SDL_Color idleColor;
    Sound music;
    Sound click;
} MenuSpec;

// Show the menu until an option is chosen.
// Returns the option index, or -1 for the last option or a closed window.
int menu_run(App *app, const MenuSpec *spec);

#endif
