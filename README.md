# Pac Man ING2

A Pac-Man style game with randomly generated mazes, built with SDL2.

## Canonical build system

The canonical/reproducible build entry point is now **CMake** (`CMakeLists.txt` at repo root).

`Projectp.dev` is kept as an optional legacy IDE project file for Dev-C++ users, but it is **not** the source of truth for CI/release builds.

## Source layout

All the C code is in `src/`. Each module has a header with its interface and a `.c` file with its implementation.

| Module | Role |
| --- | --- |
| `main.c` | Startup, main menu, level selection, shutdown |
| `game.c` | One level: rules, collisions, HUD, pause menu |
| `pac.c`, `ghost.c` | Pac Man and the ghosts (movement, targets, drawing) |
| `maze.c` | The plane (grid of cells), links, food, maze generation, path finding. No SDL |
| `maze_draw.c` | Drawing the plane |
| `save.c`, `siphash.c` | High scores, unlocked levels and leader board files, signed with SipHash. No SDL |
| `menu.c`, `screens.c`, `button.c` | Menus, leader board, credits, score count, name entry, text |
| `assets.c`, `audio.c` | Textures and sounds, loaded once at startup |
| `resources.c` | Opening the game files, built into the executable or read from the game folder |
| `platform.c`, `config.h` | Finding the game folder and the save folder, constants |

### Game files

With CMake and GCC or Clang, the images, fonts and sounds are built into the executable (`PACMAN_EMBED_ASSETS`, on by default). Only the files the code uses are built in: every PNG in `images/`, the fonts named in `src/config.h` and the sounds named in `src/audio.c`. `cmake/EmbedAssets.cmake` reads those two files, so the list follows the code.

With `-DPACMAN_EMBED_ASSETS=OFF`, `Makefile.win` or Dev-C++, the game reads `images/`, `fonts/` and `sounds/` from the game folder. It finds that folder from the current directory, the executable's directory, or its parent, so `./build/Projectp` works from the repository root or from `build/`.

### Saves

The saves are in the user's save folder, from `SDL_GetPrefPath`:

- Windows: `%APPDATA%\ING2\Pac Man\`
- Linux: `~/.local/share/ING2/Pac Man/`

`progress.sav` holds the high scores and unlocked levels. `records.sav` holds the leader board, which keeps the best 100 games. Both are binary and signed with a key built into the game. If a file was edited or damaged, the game ignores it and starts that file afresh. This stops editing the files by hand. It does not stop a determined player who takes the key out of the executable or edits the game's memory: a game that runs on the player's computer cannot prevent that.

The first version saved text files in `data/` (`high.dat`, `records.dat`). On its first start, the game imports them from the game folder into the save folder, then renames them to `*.imported`, so they are imported once only.

The environment variable `PACMAN_SAVE_DIR` names another save folder and turns the import off. The smoke test uses it.

## Dependencies

You need the following development packages:

- SDL2
- SDL2_image
- SDL2_mixer
- SDL2_ttf
- C compiler (GCC/Clang/MSVC)
- CMake 3.16+

## Build on Linux (Ubuntu/Debian example)

Install dependencies:

```bash
sudo apt update
sudo apt install -y build-essential cmake libsdl2-dev libsdl2-image-dev libsdl2-mixer-dev libsdl2-ttf-dev
```

Configure and build:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

Run:

```bash
./build/Projectp
```

## Build on Windows (MSYS2/MinGW recommended)

Install dependencies in **MSYS2 MinGW x64 shell**:

```bash
pacman -S --needed mingw-w64-x86_64-toolchain mingw-w64-x86_64-cmake mingw-w64-x86_64-SDL2 mingw-w64-x86_64-SDL2_image mingw-w64-x86_64-SDL2_mixer mingw-w64-x86_64-SDL2_ttf
```

Configure and build:

```bash
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

Run:

```bash
./build/Projectp.exe
```

This build needs the SDL DLLs of MSYS2 to run. For a game you can give to players, see the next section.

## Windows release: one executable and an installer

`-DPACMAN_STATIC_SDL=ON` links SDL statically from the SDL2 MinGW release files in `SDL2/x86_64-w64-mingw32` (set `PACMAN_SDL2_DIR` to use others). With the game files built in, `Projectp.exe` is the whole game: about 42 MB, and it needs no DLL and no folder next to it.

```bash
cmake -S . -B build-release -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release -DPACMAN_STATIC_SDL=ON
cmake --build build-release -j
cd build-release && cpack -C Release
```

`cpack` makes `PacMan-<version>-win64.zip`, which holds the executable. If [Inno Setup 6](https://jrsoftware.org/isinfo.php) is installed and CMake is 3.27 or newer, it also makes the installer `PacMan-<version>-win64.exe`. CMake looks for `ISCC.exe` in the usual Inno Setup folders, or set `-DPACMAN_ISCC=<path to ISCC.exe>`. The installer:

- installs for the current user, without administrator rights (or for all users, if the user chooses),
- adds a Start menu folder with the game and its uninstaller, and optionally a desktop icon,
- keeps the saves when the game is uninstalled, because they are in the save folder.

The `windows-package` job of the release workflow builds these three files and uploads them as the `pacman-windows` artifact.

Windows shows a SmartScreen warning for both files, because they are not signed.

## Tests

The unit tests cover the maze logic and the save files. They do not need SDL and run with CTest:

```bash
ctest --test-dir build --output-on-failure
```

To check for memory errors, configure with sanitizers (GCC or Clang on Linux/macOS):

```bash
cmake -S . -B build-asan -DCMAKE_BUILD_TYPE=Debug -DPACMAN_ENABLE_SANITIZERS=ON -DPACMAN_BUILD_SMOKE_TEST=ON
cmake --build build-asan -j
ctest --test-dir build-asan --output-on-failure
```

`pacman_smoke` drives the real game with scripted input on SDL's dummy video and audio drivers: a level played to game over, Random and Crazy levels, menus, name entry and the full `main()` flow. It saves into `pacman_smoke_saves` in the temp folder (or `PACMAN_SAVE_DIR`), so it leaves your saves alone. It takes about three minutes.

## Legacy Dev-C++/MinGW makefile (optional)

`Makefile.win` is kept for compatibility and supports configurable paths. It compiles every file in `src/` into `obj/`. Its builds use the SDL DLLs and read the game files from the game folder.

Examples:

```bash
mingw32-make -f Makefile.win
```

With explicit tool/dependency locations:

```bash
mingw32-make -f Makefile.win MINGW_PREFIX="C:/Program Files (x86)/Dev-Cpp/MinGW64" SDL2_DIR="C:/SDL2/x86_64-w64-mingw32"
```
