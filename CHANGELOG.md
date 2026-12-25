# Changelog

All notable changes to Void Invaders are listed here. Versions follow the
tags on the [releases page](https://github.com/HilthonTT/spaceinvaders.c/releases).

## [Unreleased]

## [1.1.0] - 2026-12-25

Play in the browser or on a phone, a second boss, diving aliens, combos and
a daily run.

### Added

- Play in the browser: `make web` builds the game with Emscripten, and the
  website serves it at `/play/`. Settings, high scores and stats are kept
  in the browser's storage.
- Play on a phone or tablet: the game fills the screen and stays sharp,
  menus take taps, and touch buttons to move, fire and pause show during a
  wave. Held upright, the playfield moves above the buttons. High score
  initials can be picked by tapping or clicking the arrows.
- A score multiplier: every eight hits in a row raise it, up to x4, and a
  miss or a lost ship resets it. A spread volley only breaks it if none of
  its shots hit. The HUD shows the multiplier and the run, and the game
  over summary and stats keep the best combo.
- Grazes: an alien bullet that passes close by without hitting scores
  points.
- Aliens shot close to the bunkers are worth double.
- Graded wave bonuses: on top of the clear bonus, extra for losing no
  ships, for a quick clear and for good accuracy, listed as the wave ends.
- Diving aliens: from wave 2, darts and crabs break formation, loop out and
  swoop at the ship, firing once on the way, then come back in from the
  top. Shot while diving they are worth double; one that rams the ship
  costs a life.
- Armoured brutes on the front row from wave 3 (wave 6 on easy), which
  take two hits and glow red once cracked, and crabs that sometimes fire a
  three-way spread from wave 4.
- A warning when one alien is left, which then dives twice as often.
- A short freeze on big hits: the last alien of a wave, a mothership, the
  Hive Queen and the ship.
- A daily run on the main menu: the same seed for everyone on the same day,
  at normal difficulty, with the day's best score kept and shown.
- A second boss, the Dreadnought, which takes turns with the Hive Queen
  every fifth wave: a giant mothership that sweeps from side to side
  bombing as it goes, drops curtains of shots with one gap in them, and
  once half beaten fires aimed pairs from both ends.
- Boss music, synthesized by the game, that plays while a boss is on
  screen, holds while paused and fades as the boss goes up.
- Something new every ten waves once the difficulty levels off: from wave
  11 the diamond and pincer formations and brutes that dive too, from wave
  21 armoured darts on the top row and divers that fire twice, and from
  wave 31 a faster hive every ten waves. The wave banner announces what is
  new, including the dives, armour and crab spreads of the early waves.
- An accessibility screen in the settings with screen shake, reduce
  flashing (no white flashes, steady warnings and blinking text), a
  colour-blind mode (blue and orange for green and red), outlined enemy
  shots, and the size of the touch buttons and which side fire is on.
- A short countdown when a paused game resumes, to find the ship and the
  keys again.

### Changed

- Screen shake has moved to the accessibility screen.
- The game rules are split into game.c and a file for each part of the
  playfield, and the menus into a file for each screen.
- The March beat setting is now Beat & music, as it sets the boss music
  too.
- The stats count bosses beaten rather than Hive Queens, and show the best
  combo.
- Shots fired with nothing to hit, while a wave warps in or a boss arrives
  or goes up, no longer break the combo or count against accuracy.

### Fixed

- Once the formation had landed, a shot still in the air could score an
  extra ship, which then respawned under the aliens instead of the game
  ending.
- On a touch screen, a finger still held on the fire side as the game
  ended could press a game over button as it lifted.
- The seed for a new game, taken from the clock, was undefined once the
  game had been open for about 71 minutes.
- Asking for a binding's key names into an empty buffer wrote past it.
- The Hive Queen stalled for a moment whenever her bob lifted her above
  where she flies in to, so her weave stuttered and the autopilot aimed
  wrong.
- The formation forgot about aliens out diving when it turned at an edge,
  so one could come back to a place off the screen, where it could not be
  shot and sent the formation down a row on every step.
- A diving alien coming back could chase a fast formation for seconds
  before it found its place, and one by the side of the screen looped off
  it and jumped back.
- A mothership shot as it flew in or out could drop its power-up off the
  side of the screen, out of reach.
- A hit on the shield scored grazes for the bullets next to it.
- A shot still in the air as the formation landed could destroy the last
  of it, win an extra ship and carry on the game.
- A fire or move key still held as the game ended filled in the high score
  initials.
- Alt+Enter also pressed the selected menu button as it toggled
  fullscreen.

## [1.0.0] - 2026-12-01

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

[Unreleased]: https://github.com/HilthonTT/spaceinvaders.c/compare/v1.1.0...HEAD
[1.1.0]: https://github.com/HilthonTT/spaceinvaders.c/compare/v1.0.0...v1.1.0
[1.0.0]: https://github.com/HilthonTT/spaceinvaders.c/releases/tag/v1.0.0
