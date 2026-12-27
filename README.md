# Pac-Man (ING2)

A Pac-Man game I built in C with SDL2 for an ING2 school project. Instead of reusing a fixed map, every level generates a fresh random maze: eat the dots, dodge the ghosts, and try to climb the high-score table (stored in `data/`).

Play it online: [ninjashadowboy.github.io/Pac-Man-ING2](https://ninjashadowboy.github.io/Pac-Man-ING2/)

The online version is a rewrite in Blood, with a 3D view. Its source is in [`blood/`](blood/README.md); the rest of this page is about the C version.

## Controls

| Key | Action |
| --- | --- |
| Arrow keys | Move Pac-Man and navigate menus |
| Enter | Select menu option |
| Space | Pause / resume |

The online version also works on phones and tablets: swipe to move, tap to choose.

Always launch the game from the repo root so it can find `images/`, `sounds/`, `fonts/`, and `data/` via relative paths.

## Play on Windows

If you just want to try it, clone the repo and double-click `Projectp.exe`. The SDL2 DLLs it needs sit next to it.

## Build from source

CMake (`CMakeLists.txt`) is the main build setup. You need a C compiler, CMake 3.16+, and dev packages for `SDL2`, `SDL2_image`, `SDL2_mixer`, and `SDL2_ttf`.

**Linux (Ubuntu/Debian):**

```bash
sudo apt install -y build-essential cmake libsdl2-dev libsdl2-image-dev libsdl2-mixer-dev libsdl2-ttf-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/Projectp
```

**Windows (MSYS2 MinGW x64 shell):**

```bash
pacman -S --needed mingw-w64-x86_64-toolchain mingw-w64-x86_64-cmake mingw-w64-x86_64-SDL2 mingw-w64-x86_64-SDL2_image mingw-w64-x86_64-SDL2_mixer mingw-w64-x86_64-SDL2_ttf
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/Projectp.exe
```

## Legacy Dev-C++ files

I originally wrote this in Dev-C++, so `Projectp.dev` and `Makefile.win` are still in the repo if you want them (`mingw32-make -f Makefile.win`), with optional `MINGW_PREFIX` and `SDL2_DIR` overrides.
