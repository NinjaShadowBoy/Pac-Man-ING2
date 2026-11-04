#include "screens.h"

#include <string.h>

#include "audio.h"
#include "config.h"
#include "save.h"

#define LEADERBOARD_SIZE 20
#define STATIC_FRAME_MS 16
#define CARET_BLINK_MS 300

static const SDL_Color WHITE = {255, 255, 255, 255};
static const SDL_Color YELLOW = {255, 255, 0, 255};

// Wait for a key press, redrawing the buttons. Returns early on quit
static void show_until_key(App *app, const Button *buttons, int numButtons) {
    for (;;) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                app->quit = true;
                return;
            }
            if (event.type == SDL_KEYDOWN) {
                return;
            }
        }
        SDL_SetRenderDrawColor(app->renderer, 0, 0, 30, 255);
        SDL_RenderClear(app->renderer);
        for (int i = 0; i < numButtons; i++) {
            button_draw(&buttons[i]);
        }
        SDL_RenderPresent(app->renderer);
        SDL_Delay(STATIC_FRAME_MS);
    }
}

void screen_leaderboard(App *app) {
    SDL_Renderer *r = app->renderer;
    audio_fade_in(SOUND_LEADERBOARDS, -1, 500);

    // Button 0 is the header, then one per record
    Button buttons[LEADERBOARD_SIZE + 1];
    char text[128];
    SDL_snprintf(text, sizeof text, "         %s              %s   %s   %s", "Name", "Mode", "lvl", "Score");
    buttons[0] = button_create(r, FONT_MENU, 70, YELLOW, text);
    buttons[0].rect.x = 100;
    buttons[0].rect.y = 100;

    Record records[LEADERBOARD_SIZE];
    int numRecords = 0;
    if (records_load(app->recordsPath, records, LEADERBOARD_SIZE, &numRecords) == SAVE_INVALID) {
        SDL_Log("The leader board in %s is damaged or was edited", app->recordsPath);
    }
    const SDL_Color white = {230, 230, 230, 255};
    const SDL_Color cream = {230, 230, 150, 255};
    int y = buttons[0].rect.y + buttons[0].rect.h;
    for (int i = 0; i < numRecords; i++) {
        const Record *rec = &records[i];
        SDL_snprintf(text, sizeof text, "%2d> %-20s%-10s%-4d  %d", i + 1, rec->name, rec->mode, rec->level + 1, rec->score);
        Button *b = &buttons[i + 1];
        *b = button_create(r, FONT_HUD, 30, i % 2 ? white : cream, text);
        b->rect.x = buttons[0].rect.x;
        b->rect.y = y;
        y += b->rect.h;
    }

    show_until_key(app, buttons, numRecords + 1);
    for (int i = 0; i <= numRecords; i++) {
        button_destroy(&buttons[i]);
    }
    audio_fade_out(SOUND_LEADERBOARDS, 1000);
    screen_wipe(app, -1000, 3000);
}

void screen_credits(App *app) {
    SDL_Renderer *r = app->renderer;
    audio_fade_in(SOUND_LEADERBOARDS, -1, 500);

    static const char *const lines[] = {
        "Developed by Abena Alex Nelson Ryan",
        "at Saint Jean University during his",
        "last year of common core (2023-2024).",
        "From March to May 2024 ",
        "      Don't forget!! ...  Have fun ;)",
    };
    enum { NUM_LINES = sizeof lines / sizeof lines[0] };

    Button buttons[NUM_LINES + 1];
    buttons[0] = button_create(r, FONT_MENU, 100, YELLOW, "Credits");
    buttons[0].rect.x = 100;
    buttons[0].rect.y = 100;
    for (int i = 0; i < NUM_LINES; i++) {
        bool last = i == NUM_LINES - 1;
        Button *b = &buttons[i + 1];
        const Button *above = &buttons[i];
        *b = button_create(r, last ? FONT_MENU : FONT_CREDITS, last ? 60 : 50, WHITE, lines[i]);
        b->rect.x = above->rect.x;
        b->rect.y = above->rect.y + above->rect.h;
        if (last) {
            b->rect.y += b->rect.h; // Blank line before the last one
        }
    }

    show_until_key(app, buttons, NUM_LINES + 1);
    for (int i = 0; i <= NUM_LINES; i++) {
        button_destroy(&buttons[i]);
    }
    audio_fade_out(SOUND_LEADERBOARDS, 1000);
    screen_wipe(app, -1000, 3000);
}

// Count shown up by step every frame until it reaches target. A coin
// sound plays every coinMs. Returns false if the window was closed
typedef struct {
    float shown;
    int step;
    int coinMs;
    Uint64 lastCoin;
} Counter;

static bool counter_tick(App *app, Counter *c, bool fasterCoins, int *pauseMs) {
    c->shown += (float)c->step;
    if (ms_since(c->lastCoin) > c->coinMs) {
        audio_play(SOUND_COIN, 0);
        c->lastCoin = SDL_GetTicks64();
    }
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT) {
            app->quit = true;
            return false;
        }
        if (event.type == SDL_KEYDOWN) { // Keys speed the count up
            c->step += 5;
            if (fasterCoins) {
                c->coinMs -= 10;
            } else if (*pauseMs > 0) {
                *pauseMs -= 100;
            }
        }
    }
    return true;
}

static void wait_for_key_or_click(App *app) {
    SDL_Event event;
    while (!app->quit && SDL_WaitEvent(&event)) {
        if (event.type == SDL_QUIT) {
            app->quit = true;
        } else if (event.type == SDL_KEYDOWN || event.type == SDL_MOUSEBUTTONDOWN) {
            return;
        }
    }
}

void screen_score_animation(App *app, int score, float multiplier) {
    SDL_Renderer *r = app->renderer;
    const SDL_Rect area = {500, 400, 600, 200};

    DigitSet digits;
    digits_create(&digits, r, 60, (SDL_Color){255, 255, 25, 255});
    int digitW = digits.digits[0].rect.w;
    int digitH = digits.digits[0].rect.h;
    Button label = button_create(r, FONT_HUD, 50, WHITE, "Score: ");
    label.rect.x = area.x + 4;
    label.rect.y = area.y + 4;
    char text[16];
    SDL_snprintf(text, sizeof text, "x%.1f", multiplier);
    Button times = button_create(r, FONT_HUD, 50, WHITE, text);
    times.rect.x = (int)(area.x + digitW * 3.5);
    times.rect.y = (int)(area.y + digitH * 0.8);
    int numberX = label.rect.x + label.rect.w;

    Counter counter = {.shown = 0, .step = 5, .coinMs = 80, .lastCoin = SDL_GetTicks64()};
    int pauseMs = 500;
    audio_play(SOUND_COIN, 0);

    // Count up to the score
    bool counting = true;
    while (counting && counter_tick(app, &counter, false, &pauseMs)) {
        if (counter.shown >= (float)score) {
            counter.shown = (float)score;
            counting = false;
        }
        SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
        SDL_RenderFillRect(r, &area);
        button_draw(&label);
        digits_draw(&digits, (int)counter.shown, numberX, label.rect.y);
        SDL_RenderPresent(r);
    }
    if (!app->quit) {
        SDL_Delay(300);
        button_draw(&times);
        SDL_RenderPresent(r);
        SDL_Delay((Uint32)(pauseMs > 0 ? pauseMs : 0));
    }

    // Count up to the score times the multiplier
    float total = (float)score * multiplier;
    counting = !app->quit;
    while (counting && counter_tick(app, &counter, true, &pauseMs)) {
        if (counter.shown >= total) {
            counter.shown = total;
            counting = false;
        }
        SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
        SDL_RenderFillRect(r, &area);
        button_draw(&label);
        digits_draw(&digits, score, numberX, label.rect.y);
        button_draw(&times);
        digits_draw(&digits, (int)counter.shown, numberX, (int)(label.rect.y + digitH * 1.25));
        SDL_RenderPresent(r);
    }
    if (!app->quit) {
        SDL_Delay(1500);
        SDL_FlushEvents(SDL_KEYDOWN, SDL_MOUSEBUTTONUP); // Ignore keys mashed during the count
        wait_for_key_or_click(app);
    }

    button_destroy(&label);
    button_destroy(&times);
    digits_destroy(&digits);
}

// Remove the last UTF-8 character of text
static void pop_utf8_char(char *text) {
    size_t len = strlen(text);
    while (len > 0) {
        len--;
        bool continuation = ((unsigned char)text[len] & 0xC0) == 0x80;
        text[len] = '\0';
        if (!continuation) {
            break;
        }
    }
}

void screen_name_entry(App *app, char *name, size_t nameSize) {
    SDL_Renderer *r = app->renderer;
    const int x = 10;
    const int y = 400;
    const int fontSize = 55;
    const SDL_Rect area = {x - 100, y, 5000, 200};

    Button prompt = button_create(r, FONT_NAME_ENTRY, fontSize, WHITE, "Who are you? -> ");
    prompt.rect.x = x;
    prompt.rect.y = (int)(area.y + area.h - prompt.rect.w / 2.5);
    Button caret = button_create(r, FONT_NAME_ENTRY, fontSize, WHITE, "|");

    char word[RECORD_NAME_SIZE] = "";
    Button text = button_create(r, FONT_NAME_ENTRY, fontSize, WHITE, word);
    bool changed = false;
    bool showCaret = false;
    Uint64 caretTimer = SDL_GetTicks64();
    bool running = true;

    SDL_StartTextInput();
    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                app->quit = true;
                running = false;
            } else if (event.type == SDL_TEXTINPUT) {
                // Only whole characters that fit
                if (strlen(word) + strlen(event.text.text) < sizeof word) {
                    strcat(word, event.text.text);
                    changed = true;
                    audio_play(SOUND_TYPE, 0);
                }
            } else if (event.type == SDL_KEYUP && word[0] != '\0') {
                if (event.key.keysym.sym == SDLK_BACKSPACE) {
                    pop_utf8_char(word);
                    changed = true;
                } else if (event.key.keysym.sym == SDLK_RETURN || event.key.keysym.sym == SDLK_KP_ENTER) {
                    running = false;
                }
            }
        }

        if (changed) {
            button_destroy(&text);
            text = button_create(r, FONT_NAME_ENTRY, fontSize, WHITE, word);
            changed = false;
        }
        text.rect.x = prompt.rect.x + prompt.rect.w;
        text.rect.y = prompt.rect.y;

        SDL_SetRenderDrawColor(r, 0, 0, 20, 255);
        SDL_RenderFillRect(r, &area);
        button_draw(&prompt);
        button_draw(&text);
        if (ms_since(caretTimer) > CARET_BLINK_MS) {
            showCaret = !showCaret;
            caretTimer = SDL_GetTicks64();
        }
        if (showCaret) {
            caret.rect.x = text.rect.x + text.rect.w;
            caret.rect.y = text.rect.y;
            button_draw(&caret);
        }
        SDL_RenderPresent(r);
        SDL_Delay(STATIC_FRAME_MS);
    }
    SDL_StopTextInput();

    SDL_strlcpy(name, word, nameSize);
    button_destroy(&prompt);
    button_destroy(&caret);
    button_destroy(&text);
}

void screen_wipe(App *app, int from, int to) {
    SDL_Renderer *r = app->renderer;
    SDL_SetRenderDrawColor(r, 0, 0, 30, 255);
    for (int i = from; i < to && !app->quit; i += 2) {
        SDL_RenderDrawLine(r, i, 0, i, 1200);
        SDL_RenderDrawLine(r, i + 1, 0, i + 1, 1200);
        SDL_RenderPresent(r);
        if ((i - from) % 64 == 0) {
            app_pump_events(app);
        }
    }
}
