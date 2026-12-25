# spaceinvaders.c

**Void Invaders**, a fixed-screen arcade shooter written in C11 with [raylib](https://www.raylib.com/).

**Website:** <https://hilthontt.github.io/spaceinvaders.c/> · **Play:** [in your browser](https://hilthontt.github.io/spaceinvaders.c/play/) · **Download:** [latest release](https://github.com/HilthonTT/spaceinvaders.c/releases/latest)

![The first wave, played by the built-in autopilot](docs/gameplay.gif)

- A marching alien formation that speeds up as it thins out, drops a row at each edge, and wins if it lands.
- Three kinds of alien with their own shots, a mothership that drifts over for bonus points, and two bosses that take turns every fifth wave: the Hive Queen, who weaves and fires fans of shots, and the Dreadnought, a giant mothership that bombs as it sweeps and drops curtains of shots with one gap.
- Darts and crabs that break formation and dive at you, and armoured brutes on the front row in later waves.
- Something new every ten waves: from wave 11 two more formations and brutes that dive too, from wave 21 armoured darts and divers that fire twice, and from wave 31 a faster hive. The wave banner says what is new.
- A score multiplier for hits in a row, points for grazing past bullets and for close kills, and graded bonuses for clearing a wave quickly, accurately and without losing a ship.
- A daily run with the same seed for everyone that day.
- Six formations (block, chevron, fortress and checker, then diamond and pincer from wave 11), each wave harder than the last until wave 11.
- Bunkers that erode pixel by pixel, from your shots, theirs, and aliens marching through them.
- Power-ups: rapid fire, spread shot, a shield and extra ships.
- Three difficulties. Easy gives you four ships and slower, sparser fire; hard gives you two and a faster, angrier hive.
- A top-ten high score table with arcade-style initials, and lasting stats across every game you play: games, best wave, aliens, motherships, bosses, accuracy, best combo and time played.
- Menus with mouse, keyboard or gamepad, and on-screen button prompts that switch between keyboard and gamepad.
- Settings for difficulty, sound and beat and music volume, scanlines and fullscreen, and keys you can rebind.
- Accessibility settings: screen shake, reduced flashing, a colour-blind palette, outlined enemy shots, and the size and side of the touch buttons.
- All the art and sound are built into the program, so it is a single file to run.

| The Hive Queen                          | Wave 3                                 |
| --------------------------------------- | -------------------------------------- |
| ![Boss fight](docs/boss.gif)            | ![Wave 3](docs/screenshot.png)         |

| The Dreadnought                                  | Accessibility                                |
| ------------------------------------------------ | -------------------------------------------- |
| ![The Dreadnought](docs/dreadnought.png)         | ![Accessibility](docs/accessibility.png)     |

| Main menu                   | How to play                   |
| --------------------------- | ----------------------------- |
| ![Main menu](docs/menu.png) | ![How to play](docs/help.png) |

| New high score                                        | Game over                          |
| ----------------------------------------------------- | ---------------------------------- |
| ![Entering initials](docs/high_score_entry.png)       | ![Game over](docs/game_over.png)   |

| High scores                            | Settings                       |
| -------------------------------------- | ------------------------------ |
| ![High scores](docs/high_scores.png)   | ![Settings](docs/settings.png) |

| Controls                       | Your stats                   |
| ------------------------------ | ---------------------------- |
| ![Controls](docs/controls.png) | ![Your stats](docs/stats.png) |

## Download

[Play it in your browser](https://hilthontt.github.io/spaceinvaders.c/play/), nothing to install, on a computer or a phone. On a touch screen, buttons appear once a wave starts: hold the left side to move, the right side to fire, and tap the top corner to pause (**Settings > Accessibility** makes the buttons bigger or smaller, or swaps the sides for left-handed play); turn a phone sideways for the biggest view. Your settings, high scores and stats are kept in the browser.

Each [release](https://github.com/HilthonTT/spaceinvaders.c/releases/latest) has builds for Windows (x86_64), Linux (x86_64) and macOS (Apple Silicon). Unpack one and run `spaceinvaders` (`spaceinvaders.exe` on Windows); nothing to install. The builds aren't code-signed, so Windows SmartScreen and macOS Gatekeeper warn the first time. Each release lists SHA-256 checksums and build provenance you can check with `gh attestation verify`.

## Requirements

- A C11 compiler (GCC or Clang; on Windows, MinGW-w64)
- GNU Make, `curl` and `tar`
- [raylib](https://www.raylib.com/) 5.5. If `pkg-config` finds an installed raylib it is used; otherwise `make` downloads and builds raylib into `build/deps/`. On Debian/Ubuntu that needs the X11 and OpenGL headers:

  ```sh
  sudo apt install libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl1-mesa-dev
  ```

- Optional: `clang-format` and `clang-tidy` for the code checks

## Building

```sh
make                  # debug build -> build/debug/spaceinvaders
make BUILD=release    # optimized build -> build/release/spaceinvaders
make BUILD=sanitize   # ASan + UBSan build
make run              # build and run
make test             # build and run the unit tests
make web              # browser build -> build/release-web/spaceinvaders.html
```

`make web` needs [Emscripten](https://emscripten.org/docs/getting_started/downloads.html)'s `emcc` on the `PATH`. Browsers will not run it from a `file://` URL, so serve the folder, for example with `python3 -m http.server -d build/release-web`, and open `spaceinvaders.html`. In the browser there is no Quit, and Fullscreen fills the screen with the page.

Use `CC=clang` or `CC=gcc` to pick a compiler and `WERROR=1` to treat warnings as errors. The version in the menu and `--version` comes from the latest `v*` git tag, or `dev-<commit>` between releases; `VERSION=...` overrides it. Run `make clean` after switching compilers; `make distclean` also removes the downloaded raylib.

On Windows, build from an [MSYS2](https://www.msys2.org/) MINGW64 shell with `pacman -S make mingw-w64-x86_64-gcc` installed. A MinGW-w64 compiler is detected automatically, and the build goes to `build/<mode>-windows/spaceinvaders.exe`.

## Playing

```sh
make run                                   # open the main menu
./build/debug/spaceinvaders --wave 5       # jump straight to wave 5
./build/debug/spaceinvaders --version      # print the version
```

A game started with `--wave N` restarts at wave N from the pause menu and from Play again.

Shoot every alien to clear a wave. Each kind is worth different points: darts 30, crabs 20, brutes 10, and the mothership 50 to 300. You have three ships and earn another every 5000 points. The game ends when you lose your last ship, or at once if the formation reaches the ground.

| Keyboard (default)              | Gamepad              | Action                          |
| ------------------------------- | -------------------- | ------------------------------- |
| left / right, `A` `D`           | d-pad / left stick   | move                            |
| `Space` / `Z` / `J` / up        | A / X / right trigger | fire (hold to keep firing)     |
| `Esc` / `P`                     | Start                | pause                           |
| `F11` / `Alt+Enter`             |                      | toggle fullscreen               |

**Settings > Controls** rebinds the keyboard: moving left, moving right, firing and pausing each take up to four keys. Pick a slot and press a key; `Delete` clears it, and binding a key another action uses moves it there. `Esc` always pauses, and `Enter`, `F11`, `Backspace` and `Delete` stay with the menus. The on-screen prompts show the keys you chose.

Menus work with the mouse, the arrow keys and `Enter`, or a gamepad. The game pauses itself when the window loses focus, and counts down from three before it goes on.

Power-ups fall from shot aliens now and then, and always from the mothership:

| Power-up    | Effect                                 |
| ----------- | -------------------------------------- |
| Rapid fire  | fire much faster, for 8 seconds        |
| Spread shot | three shots at once, for 8 seconds     |
| Shield      | blocks one hit, for up to 15 seconds   |
| Extra life  | one more ship (500 points if you have six) |

**Difficulty**, in the settings, applies from the next game:

| Difficulty | Ships | The hive                                                        |
| ---------- | ----- | --------------------------------------------------------------- |
| Easy       | 4     | marches 20% slower, fires a third as often and fewer shots at once; the bosses have a quarter less health |
| Normal     | 3     | as described above                                              |
| Hard       | 2     | marches 15% faster, fires 30% more often with two more shots allowed; the bosses have a quarter more health |

Easy and hard scores are tagged in the high score table, so the table stays fair. Turn the high scores screen with left and right to see **your stats**, totalled over every game: a game counts when it ends or when you leave it, and only games started at wave 1 count towards the best wave.

The beat and music volume sets the four-note beat the formation marches to and the music of the boss fights.

**Settings > Accessibility** has the rest: screen shake; reduce flashing, which drops the white flashes over the screen and the boss and keeps warnings and blinking text steady; a colour-blind mode, which uses blue and orange where the game uses green and red; outlined enemy shots, which puts a bright frame round every shot fired at you; and the size of the touch buttons and which side the fire button is on.

Settings, key bindings included, high scores and stats are saved in `~/.local/share/spaceinvaders` on Linux (or `$XDG_DATA_HOME/spaceinvaders`), `~/Library/Application Support/spaceinvaders` on macOS, and `%APPDATA%\spaceinvaders` on Windows. In the browser they are kept in the browser's storage for the site.

## Project layout

```text
src/            the game itself, plain C with no raylib: the rules, waves,
                difficulties, random numbers, high scores, stats and
                settings. game.c runs the waves and phases and keeps the
                score; game_player.c, game_aliens.c, game_bunkers.c and
                game_boss.c each look after one part of the playfield
src/frontend/   everything that uses raylib: drawing, effects, sound,
                input, menus and the play screen. menus.c has the main
                menu, and each other screen a menus_*.c of its own
src/main.c      window, main loop, saved files and command line
assets/         sprite sheets, UI tiles, input prompts and sounds,
                embedded into the program at build time
tests/          unit tests for everything under src/ except the frontend
tools/          the capture tool, the scripts that record docs/, and the
                social preview renderer
web/            the page and browser glue for the web build
docs/           the screenshots and GIFs in this README
site/           the GitHub Pages site
.github/        the CI, release and Pages workflows
```

The rules in `src/` never touch raylib, so `make test` runs them headless: marching and dropping, shooting and scoring, bunker damage, power-ups, both boss fights, wave progression, game over, and that a seeded game plays out the same every time.

## Screenshots and GIFs

Everything in [`docs/`](docs) is recorded by the game itself:

```sh
make media
```

This builds a capture version of the game (`make CAPTURE=1`) and runs each script in [`tools/media/`](tools/media) through it. Scripts press keys on given frames at a fixed 30 frames a second, can let the built-in autopilot play, and save screenshots and GIFs. Games use fixed seeds, so the recordings come out the same every time. It needs a display, and raylib built by `make` rather than a system copy, since it uses the GIF encoder in raylib's sources.

`make social-preview` renders the repository's social preview image, `docs/social_preview.png`, from a moment in the first wave, with the game's own renderer. It needs a display too; `make social-preview-tool` only builds it, which CI checks.

## Releasing

Push a tag such as `v1.0.0` and the Release workflow builds and tests the game on Linux, macOS and Windows, then publishes the archives on a GitHub release with checksums, build provenance and that version's section of [CHANGELOG.md](CHANGELOG.md) as the notes. The website's download section picks up the new archives by itself.

```sh
git tag v1.0.0 && git push origin v1.0.0
```

## Website

The site in [`site/`](site) is published to GitHub Pages by the Pages workflow whenever it, the game, `docs/` or the sprites and UI tiles change. The workflow builds the game with `make web` too, and `make site` puts that build in `play/`. `make site` assembles it all in `build/site`; to preview it:

```sh
make web && make site && python3 -m http.server -d build/site
```

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md).

## Credits

- `assets/sprites/aliens.png` (with its Aseprite source) and `assets/sprites/invaders.png`, the PICO-8 style sheet: the alien, ship, boss and power-up art supplied with this project. See [`assets/sprites/CREDITS.txt`](assets/sprites/CREDITS.txt).
- Everything else is by [Kenney](https://kenney.nl), released under CC0: UI Pack: Pixel Adventure (panels, buttons, ribbons and toggles; `assets/ui/panel.png` is its tile 19 with the notches filled and a dark centre), Sci-Fi Sounds, Input Prompts, Cursor Pixel Pack and Emotes Pack. See the `LICENSE*.txt` files in [`assets/`](assets).
- Text uses raylib's built-in pixel font.
- The march beat, the boss music and the jingles are synthesized by the game.

## License

The code is under the [MIT License](LICENSE).
