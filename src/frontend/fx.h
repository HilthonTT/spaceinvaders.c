#ifndef SPACEINVADERS_FX_H
#define SPACEINVADERS_FX_H

/* Effects that only decorate the game: particles, score popups, emote
   bubbles, screen shake and flashes. They read the game's events but never
   change the game. */

#include "assets.h"
#include "game.h"
#include "rng.h"

#include <raylib.h>
#include <stdbool.h>

enum {
  PARTICLES_MAX = 1024,
  POPUPS_MAX = 24,
  EMOTES_MAX = 8,
};

typedef struct {
  float x;
  float y;
  float vx;
  float vy;
  float life;
  float max_life;
  float size;
  Color color;
} Particle;

/* Text that floats up from where points were scored. */
typedef struct {
  float x;
  float y;
  float time;
  char text[16];
  Color color;
} Popup;

typedef enum {
  FOLLOW_NONE,
  FOLLOW_ALIEN,
  FOLLOW_UFO,
  FOLLOW_BOSS,
  FOLLOW_PLAYER,
} Follow;

/* A speech bubble icon over someone, such as an alien laughing. */
typedef struct {
  bool active;
  Tex texture;
  Follow follow;
  int row;
  int col;
  float x;
  float y;
  float time;
  float length;
} Emote;

typedef struct {
  Particle particles[PARTICLES_MAX];
  int particle_count;
  Popup popups[POPUPS_MAX];
  Emote emotes[EMOTES_MAX];
  /* Pixels of shake, decaying. */
  float shake;
  /* Strength of a white screen flash, 0 to 1. */
  float flash;
  float boom_timer;
  /* Whether the boss already got angry this fight. */
  bool boss_angry;
  /* Whether shake is allowed, as passed to the last fx_events. */
  bool shake_on;
  Rng rng;
} Fx;

void fx_clear(Fx *fx);

/* Turns the game's events from its last update into effects. */
void fx_events(Fx *fx, const Game *game, bool shake);

void fx_update(Fx *fx, const Game *game, float dt);

/* On the canvas. */
void fx_draw(const Fx *fx, const Assets *assets, const Game *game);

/* On the UI layer. */
void fx_draw_ui(const Fx *fx);

/* The shake offset to draw the canvas at, in canvas pixels. */
Vector2 fx_shake_offset(const Fx *fx, float time);

#endif
