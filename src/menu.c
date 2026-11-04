#include "menu.h"

#include "config.h"

#define MENU_MAX_OPTIONS (MAX_LEVELS + 1)
#define SELECTED_SHIFT 20 // The highlighted option moves right by this much
#define COLUMN_GAP 80
#define BOTTOM_MARGIN 20

typedef struct {
    Button idle;
    Button selected;
} OptionButtons;

typedef struct {
    const MenuSpec *spec;
    int numOptions;
    int choice;
    bool running;
    Button title;
    OptionButtons options[MENU_MAX_OPTIONS];
} Menu;

static void layout(Menu *m, SDL_Renderer *renderer) {
    const MenuSpec *spec = m->spec;
    m->title = button_create(renderer, FONT_MENU, spec->fontSize * 2, spec->selectedColor, spec->title);
    m->title.rect.x = spec->x;
    m->title.rect.y = spec->y;

    int maxWidth = 0;
    for (int i = 0; i < m->numOptions; i++) {
        OptionButtons *o = &m->options[i];
        o->idle = button_create(renderer, FONT_MENU_IDLE, spec->fontSize, spec->idleColor, spec->options[i]);
        o->selected = button_create(renderer, FONT_MENU, spec->fontSize, spec->selectedColor, spec->options[i]);
        if (o->idle.rect.w > maxWidth) {
            maxWidth = o->idle.rect.w;
        }
    }

    // One column, or several when the options do not fit on the screen
    int top = spec->y + m->title.rect.h * 2;
    int rowHeight = m->numOptions > 0 && m->options[0].idle.rect.h > 0 ? m->options[0].idle.rect.h : 1;
    int rowsPerColumn = (LOGICAL_HEIGHT - BOTTOM_MARGIN - top) / rowHeight;
    if (rowsPerColumn < 1) {
        rowsPerColumn = 1;
    }
    for (int i = 0; i < m->numOptions; i++) {
        OptionButtons *o = &m->options[i];
        int x = spec->x + spec->indent + (i / rowsPerColumn) * (maxWidth + SELECTED_SHIFT + COLUMN_GAP);
        int y = top + (i % rowsPerColumn) * rowHeight;
        o->idle.rect.x = x;
        o->idle.rect.y = y;
        o->selected.rect.x = x + SELECTED_SHIFT;
        o->selected.rect.y = y;
    }
}

static int option_at(const Menu *m, int x, int y) {
    SDL_Point point = {x, y};
    for (int i = 0; i < m->numOptions; i++) {
        if (SDL_PointInRect(&point, &m->options[i].idle.rect)) {
            return i;
        }
    }
    return -1;
}

static void handle_events(Menu *m, App *app) {
    SDL_Event event;
    // Stop once an option is chosen: later events belong to the next screen
    while (m->running && SDL_PollEvent(&event)) {
        switch (event.type) {
            case SDL_QUIT:
                app->quit = true;
                m->running = false;
                m->choice = m->numOptions - 1;
                return;
            case SDL_KEYDOWN:
                if (event.key.keysym.sym == SDLK_DOWN) {
                    m->choice = (m->choice + 1) % m->numOptions;
                } else if (event.key.keysym.sym == SDLK_UP) {
                    m->choice = (m->choice + m->numOptions - 1) % m->numOptions;
                } else if (event.key.keysym.sym == SDLK_RETURN || event.key.keysym.sym == SDLK_KP_ENTER) {
                    m->running = false;
                }
                audio_play(m->spec->click, 0);
                break;
            case SDL_MOUSEMOTION: {
                // Event coordinates are already in logical units
                int i = option_at(m, event.motion.x, event.motion.y);
                if (i >= 0 && i != m->choice) {
                    m->choice = i;
                    audio_play(m->spec->click, 0);
                }
                break;
            }
            case SDL_MOUSEBUTTONDOWN: {
                int i = option_at(m, event.button.x, event.button.y);
                if (i >= 0) {
                    m->choice = i;
                    m->running = false;
                    audio_play(m->spec->click, 0);
                }
                break;
            }
            default:
                break;
        }
    }
}

static void draw(const Menu *m, SDL_Renderer *renderer) {
    SDL_SetRenderDrawColor(renderer, 0, 0, 30, 255);
    SDL_RenderClear(renderer);
    button_draw(&m->title);
    for (int i = 0; i < m->numOptions; i++) {
        button_draw(i == m->choice ? &m->options[i].selected : &m->options[i].idle);
    }
    SDL_RenderPresent(renderer);
}

static void destroy(Menu *m) {
    button_destroy(&m->title);
    for (int i = 0; i < m->numOptions; i++) {
        button_destroy(&m->options[i].idle);
        button_destroy(&m->options[i].selected);
    }
}

int menu_run(App *app, const MenuSpec *spec) {
    if (app->quit || spec->numOptions <= 0) {
        return -1;
    }
    Menu m = {.spec = spec, .choice = 0, .running = true};
    m.numOptions = spec->numOptions < MENU_MAX_OPTIONS ? spec->numOptions : MENU_MAX_OPTIONS;
    layout(&m, app->renderer);

    audio_play(spec->music, -1);
    while (m.running) {
        handle_events(&m, app);
        draw(&m, app->renderer);
        SDL_Delay(50);
    }
    audio_halt(spec->music);
    destroy(&m);
    return m.choice == m.numOptions - 1 ? -1 : m.choice;
}
