# Contributing

## Workflow

1. Fork the repository and create a branch from `main`.
2. Make your changes, adding tests in `tests/` where relevant.
3. Run the checks below locally.
4. Open a pull request describing what changed and why.

## Local checks

```sh
make WERROR=1
make test
make BUILD=sanitize test
make format-check
make tidy
make web WERROR=1     # needs Emscripten's emcc
```

`make format` rewrites sources using the project `.clang-format`.

## Code style

- C11, no compiler extensions.
- Formatting is enforced by `clang-format`; do not hand-format.
- Functions that are not part of a header's interface are `static`.
- Every `.c` module in `src/` except `main.c` and `src/frontend/` is linked into the test binaries, so keep game rules out of the frontend to make them testable. Only `main.c` and `src/frontend/` use raylib, which keeps the tests headless.
- The game rules are spread over `game.c` and `game_*.c`, which share `game_internal.h`; only `game.h` is for the rest of the program. The menu screens likewise share `menus_internal.h`, and `menus.h` is their interface.
- The game never reads the clock or the frontend: it advances by the `dt` it is given and reports what happened through `game->events`, which the frontend turns into sound and effects.
- Assets in `assets/` are embedded as `ASSET_<FILE_NAME>` byte arrays in the generated `assets_data.h`; adding a file there is enough to embed it.
- If a change alters what the game looks like, run `make media` to refresh the README screenshots and GIFs, and `make social-preview` if it shows in the social preview. Both need a display.
- The website lives in `site/`. Preview it with `make web && make site && python3 -m http.server -d build/site`; it is published by the Pages workflow when merged to `main`.
- The browser build's page and JavaScript glue live in `web/`, and `src/frontend/web.c` is the C side. Check frontend changes there with `make web WERROR=1` (needs Emscripten), and on a phone or the browser's device mode if they touch input or layout.
- Releases are cut by pushing a `v*` tag; see the README. Add the version's section to `CHANGELOG.md` first, since the release notes come from it.
- Arithmetic between an enum constant and a float is an error in recent Clang. Use the `_F` float constants in `app.h` and `ui.h`, or cast with `(float)`.

## Adding tests

Create `tests/test_<name>.c` with its own `main`, include `test.h`, and use `EXPECT`, `EXPECT_EQ`, `RUN_TEST` and `TEST_REPORT`. The Makefile picks it up automatically.

## Commit messages

Use short, imperative subject lines, e.g. `Add boss fan attack` or `Fix bunker erosion at the edges`.
