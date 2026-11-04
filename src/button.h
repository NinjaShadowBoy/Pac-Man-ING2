#ifndef PACMAN_BUTTON_H
#define PACMAN_BUTTON_H

#include <SDL.h>

// A button is a piece of text rendered once into a texture.
// Every button_create() needs a matching button_destroy().
typedef struct {
    SDL_Renderer *renderer;
    SDL_Texture *texture; // NULL for empty text or if the font is missing
    SDL_Rect rect;        // Position and size on screen
} Button;

Button button_create(SDL_Renderer *renderer, const char *fontFile, int fontSize, SDL_Color color, const char *text);
void button_draw(const Button *b);
void button_destroy(Button *b);

// Buttons for the digits 0 to 9, used to draw numbers
typedef struct {
    Button digits[10];
} DigitSet;

void digits_create(DigitSet *set, SDL_Renderer *renderer, int fontSize, SDL_Color color);
void digits_draw(DigitSet *set, int value, int x, int y);
void digits_destroy(DigitSet *set);

#endif
