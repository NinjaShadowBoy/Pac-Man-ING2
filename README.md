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
| `save.c` | High scores, unlocked levels and leader board files. No SDL |
| `menu.c`, `screens.c`, `button.c` | Menus, leader board, credits, score count, name entry, text |
| `assets.c`, `audio.c` | Textures and sounds, loaded once at startup |
| `platform.c`, `config.h` | Finding the game folder, constants |

The game reads `images/`, `fonts/`, `sounds/` and `data/` relative to the game folder. It finds that folder from the current directory, the executable's directory, or its parent, so `./build/Projectp` works from the repository root or from `build/`.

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

`pacman_smoke` drives the real game with scripted input on SDL's dummy video and audio drivers: a level played to game over, Random and Crazy levels, menus, name entry and the full `main()` flow. It writes to `data/`, so run it from a copy of the game folder. It takes about three minutes.

## Legacy Dev-C++/MinGW makefile (optional)

`Makefile.win` is kept for compatibility and supports configurable paths. It compiles every file in `src/` into `obj/`.

Examples:

```bash
mingw32-make -f Makefile.win
```

With explicit tool/dependency locations:

```bash
mingw32-make -f Makefile.win MINGW_PREFIX="C:/Program Files (x86)/Dev-Cpp/MinGW64" SDL2_DIR="C:/SDL2/x86_64-w64-mingw32"
```
