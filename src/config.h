#ifndef PACMAN_CONFIG_H
#define PACMAN_CONFIG_H

// Window and logical rendering size. Everything is drawn in logical units and
// SDL scales the result to the real window size.
#define WINDOW_TITLE "!? Pac Man ?!"
#define WINDOW_WIDTH 1280
#define WINDOW_HEIGHT 720
#define LOGICAL_WIDTH 1400
#define LOGICAL_HEIGHT 1000

// Save files, in the save folder. That folder comes from SDL_GetPrefPath:
// %APPDATA%\ING2\Pac Man\ on Windows. Never change SAVE_ORG or SAVE_APP, or
// players lose their saves.
#define SAVE_ORG "ING2"
#define SAVE_APP "Pac Man"
#define PROGRESS_FILE "progress.sav"
#define RECORDS_FILE "records.sav"
// Environment variable naming another save folder. It also turns off the
// import of the legacy files. The tests use it to leave real saves alone.
#define SAVE_DIR_ENV "PACMAN_SAVE_DIR"

// Text save files of the first version, relative to the game folder. They
// are imported once, then renamed to *.imported
#define LEGACY_PROGRESS_FILE "data/high.dat"
#define LEGACY_RECORDS_FILE "data/records.dat"

// A file that must exist in the game folder. Used to find the assets when the
// game is started from another working directory and they are not built in.
#define ASSET_PROBE_FILE "images/Pac0.png"

// Fonts
#define FONT_HUD "fonts/joystix monospace.otf"
#define FONT_MENU "fonts/Crackman.otf"
#define FONT_MENU_IDLE "fonts/Crackman Back.otf"
#define FONT_CREDITS "fonts/consolab.ttf"
#define FONT_NAME_ENTRY "fonts/pricedown bl.otf"

// Levels past this point break the difficulty formulas (negative timers,
// division by zero in the Pac Man size step), so progression stops here.
#define MAX_LEVELS 30

#endif
