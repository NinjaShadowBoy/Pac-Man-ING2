# !? PAC MAN ?! in Blood

The ING2 Pac-Man, rewritten from C and SDL2 in [Blood](https://github.com/anomalyco/blood). It runs in
the browser as WebAssembly, and as a Linux program. The rules, timings, and picture are the original's.
The levels are shown in 3D, or in 2D as in the original.

Play it online: <https://ninjashadowboy.github.io/Pac-Man-ING2/>

## Build and play

You need Blood 0.0.23, and clang and lld for it to link with (`sudo apt install clang lld`).

    scripts/build.sh
    python3 -m http.server --directory web

Then open <http://localhost:8000>. Opening `index.html` as a file does not work: browsers only load
WebAssembly from a server.

For Linux, `scripts/build-linux.sh` makes the folder `build/pac-man`. Start `pac-man` in it, or run its
`install.sh` to add the game to the applications menu (`install.sh remove` takes it out again). Building
it also needs `sudo apt install libx11-dev libxrender-dev libpulse-dev`.

| Key | |
| --- | --- |
| Arrows | move, choose, change a setting |
| Enter | confirm |
| Space | pause |
| M | sound on or off |
| Escape | leave the settings |
| F11 | full screen (Linux program) |

On a phone or tablet, swipe anywhere to move: Pac-Man remembers the last swipe until it can turn that way,
and one stroke can take several turns. In the menus, swipe to an entry or tap it, then tap it again or press
OK. There are buttons for pause, sound and full screen (which iPhones do not have). The picture is largest
with the phone held sideways.

**Settings**, in the main menu and the pause menu, has the volume of everything, of music and of
effects, the music for the levels and the menu, and the view.

**3D** is on at first. Turn it off or on in the main menu, or with View in the settings. It raises the
flat picture: every pixel of the walls and the food becomes a block. Pac-Man is its flat picture rounded
into a ball, and the ghosts are theirs turned about their upright axis, with faces that show their mood
(`game/ghost_face.blood`). The camera follows Pac-Man and always looks the same way, so the arrows mean
what they did. Only the picture changes, not the game.

Scores, open levels and settings are saved as soon as they change: by the browser, or by the Linux
program in `~/.local/share/pac-man-blood/save.json`. The two do not share them. The first game starts
from the original's scores in `web/data`.

To add a track, put the file in `web/sounds/music`, add it to the first part of `SOUNDS` in
`game/sounds.blood`, and raise `TRACKS` and the numbers that come after it there.

## How it is made

- `game/`: the whole game: rules, screens, drawing, mixer. It has no access to the outside
  (`caps: []`), and time only passes through `Game.advance`, so the same input gives the same game.
- `wasm/`: the few calls the page makes.
- `web/`: the page. It passes on keys and swipes (`touch.js`), shows the picture, plays the sounds and
  stores the save.
  The game has the page show each picture straight from its memory (`pac_show`), without a copy.
- `desktop/`: the Linux program: a window, the sound, and the save. `vendor/minimp3` reads the music.
- `tools/`: `pack` makes `web/assets.bin` from `assets/`; `replay` plays a script without a screen;
  `bake_fonts.c` makes `assets/fonts.bin` and is only needed again if a font changes.

The 3D view is drawn without the graphics card, so that it looks the same everywhere, and has to be quick
enough for a phone. What seldom changes is kept: what stands out of the walls and the food (`Relief`), and
the blocks of the characters.

`blood test` runs the tests. Three of them replay 30 seconds of play and check every position, score
and sound against runs that were compared with the C game. They need `web/assets.bin`, so build first.

## What differs from the original

- Memory: no leaks, no reads or writes out of bounds, no use after free.
- "Settings" is new in both menus. In the main menu it comes just before "Quit".
- The original drew as fast as the computer allowed, and some effects depend on that. This one always
  makes 500 steps a second.
- A cleared level counts at once. It used to count only when the run was over.
- Unlocked levels stay unlocked, and Crazy games are recorded as Crazy.
- Level 30 is the last. From level 21 on, Crazy mode rebuilt the maze at every frame; here it waits
  half a second.
- If a random maze has food that cannot be reached, one wall is opened.
- The 3D view is new, and the default. With it off, the picture is the original's.
- Where the original flashed random colours (the walls after a power-up, the portals, the last life's
  frame), the rings of one rainbow now spread over the whole board. See `game/ripple.blood`.
- The mouse chooses the entry it points at, in the pause menu too.
- It can be played on a touch screen.

## Before you publish it

The music, and some of the fonts, are other people's work. Check that you may share them first.
