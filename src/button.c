#include "button.h"

#include <SDL_ttf.h>

#include "config.h"
#include "resources.h"

Button button_create(SDL_Renderer *renderer, const char *fontFile, int fontSize, SDL_Color color, const char *text) {
    Button b = {.renderer = renderer, .texture = NULL, .rect = {0, 0, 0, 0}};

    SDL_RWops *file = resource_open(fontFile);
    TTF_Font *font = file != NULL ? TTF_OpenFontRW(file, 1, fontSize) : NULL;
    if (font == NULL) {
        SDL_Log("Cannot open font %s: %s", fontFile, TTF_GetError());
        return b;
    }
    // Empty text renders nothing but keeps the line height, so carets and
    // layouts stay in place
    b.rect.h = TTF_FontHeight(font);
    if (text != NULL && text[0] != '\0') {
        SDL_Surface *surface = TTF_RenderUTF8_Blended(font, text, color);
        if (surface != NULL) {
            b.texture = SDL_CreateTextureFromSurface(renderer, surface);
            b.rect.w = surface->w;
            b.rect.h = surface->h;
            SDL_FreeSurface(surface);
        } else {
            SDL_Log("Cannot render text \"%s\": %s", text, TTF_GetError());
        }
    }
    TTF_CloseFont(font);
    return b;
}

void button_draw(const Button *b) {
    if (b->texture != NULL) {
        SDL_RenderCopy(b->renderer, b->texture, NULL, &b->rect);
    }
}

void button_destroy(Button *b) {
    if (b->texture != NULL) {
        SDL_DestroyTexture(b->texture);
        b->texture = NULL;
    }
}

void digits_create(DigitSet *set, SDL_Renderer *renderer, int fontSize, SDL_Color color) {
    for (int d = 0; d < 10; d++) {
        char text[2] = {(char)('0' + d), '\0'};
        set->digits[d] = button_create(renderer, FONT_HUD, fontSize, color, text);
    }
}

void digits_draw(DigitSet *set, int value, int x, int y) {
    if (value < 0) {
        value = 0;
    }
    int reversed[12]; // Digits of value, least significant first
    int numDigits = 0;
    do {
        reversed[numDigits++] = value % 10;
        value /= 10;
    } while (value > 0 && numDigits < (int)SDL_arraysize(reversed));

    for (int k = numDigits - 1; k >= 0; k--) {
        Button *digit = &set->digits[reversed[k]];
        digit->rect.x = x + (numDigits - 1 - k) * digit->rect.w;
        digit->rect.y = y;
        button_draw(digit);
    }
}

void digits_destroy(DigitSet *set) {
    for (int d = 0; d < 10; d++) {
        button_destroy(&set->digits[d]);
    }
}
