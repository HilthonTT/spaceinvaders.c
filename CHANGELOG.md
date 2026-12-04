# Changelog

All notable changes to Void Invaders are listed here. Versions follow the
tags on the [releases page](https://github.com/HilthonTT/spaceinvaders.c/releases).

## [Unreleased]

The first version.

### Added

- A marching alien formation of darts, crabs and brutes, each with its own
  shot, that speeds up as it thins out and wins if it lands.
- Four formations, harder waves as you go, and the Hive Queen boss every
  fifth wave.
- A mothership worth 50 to 300 points that always drops a power-up.
- Bunkers that erode pixel by pixel.
- Power-ups: rapid fire, spread shot, shield and extra life.
- A top-ten high score table with arcade-style initials.
- A main menu over a game that plays itself, a how to play screen, and
  settings for volume, music, screen shake, scanlines and fullscreen.
- Keyboard, mouse and gamepad controls with on-screen prompts.
- Particles, screen shake, score popups and emote bubbles.
- A capture build that records the README screenshots and GIFs.
- A website on GitHub Pages and a social preview image rendered by the game.
- Rebindable keys for moving, firing and pausing, on a new Controls screen
  in the settings; the on-screen prompts follow them.
- A release workflow that publishes Windows, Linux and macOS builds with
  checksums and build provenance when a version is tagged.
- The version, from the git tag, on the main menu and with `--version`.
- Play in the browser: `make web` builds the game with Emscripten, and the
  website serves it at `/play/`. Settings, high scores and stats are kept
  in the browser's storage.
- Play on a phone or tablet: the game fills the screen and stays sharp,
  menus take taps, and touch buttons to move, fire and pause show during a
  wave. Held upright, the playfield moves above the buttons. High score
  initials can be picked by tapping or clicking the arrows.
- Easy, normal and hard difficulties, set in the settings: easy gives four
  ships, slower marching and less fire, hard two ships and the opposite.
  High scores record the difficulty and the table tags easy and hard ones.
- Lasting stats on a second page of the high scores screen: games played,
  best wave, total score, aliens, motherships and Hive Queens destroyed,
  hits and shots, and time played, saved in `stats.txt`.

### Changed

- The Music volume setting is now called March beat, which is what it
  sets; settings files with the old `music_volume` still load.
- Restart and Play again keep the wave a game was started at with
  `--wave`.

### Fixed

- Builds with recent Clang, which rejects arithmetic between enum
  constants and floats.
- Recordings with a selected button came out slightly different each
  time, since its pointers moved with the wall clock.

[Unreleased]: https://github.com/HilthonTT/spaceinvaders.c/commits/main
