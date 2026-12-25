#ifndef SPACEINVADERS_GAME_INTERNAL_H
#define SPACEINVADERS_GAME_INTERNAL_H

/* What the parts of the game share with each other, and nothing else may
   use: game.c runs the waves and phases and keeps the score, and the rest
   each look after one part of the playfield. */

#include "game.h"

#include <stdbool.h>

/* ---- game.c ---- */

/* Records an event for the frontend. */
void game_emit(Game *game, GameEventType type, float x, float y, int value);

/* Adds points, and an extra ship for every EXTRA_LIFE_EVERY. */
void game_add_score(Game *game, int points);

/* A shot of the player's hit something worth points: the combo grows. */
void game_count_hit(Game *game, Bullet *bullet);

/* Whether there is anything for the player to shoot at: a wave in play with
   an alien, the mothership or a boss that can be hit. */
bool game_has_target(const Game *game);

/* A shot of the player's was lost without hitting anything. The combo
   breaks if it was the last of a volley that hit nothing, unless there was
   nothing to hit. */
void game_count_miss(Game *game, Bullet *bullet);

/* Ends the combo, saying so if it had a multiplier. */
void game_break_combo(Game *game, float x, float y);

/* Whether the formation has reached the ground, which ends the game. */
bool game_formation_landed(const Game *game);

/* ---- game_bunkers.c ---- */

void bunkers_build(Game *game);

/* If box touches solid cells, carves a hole of radius and returns true.
   Bullets going down carve from their lowest solid cell, going up from
   their highest. */
bool bunkers_hit(Game *game, Box box, bool downward, int radius);

/* Aliens that march into a bunker eat through it. */
void bunkers_erode(Game *game);

/* ---- game_player.c ---- */

void player_update(Game *game, GameInput input, float dt);

/* The ship is hit: its shield takes it, or it loses a life. */
void player_hit(Game *game);

/* The formation has landed: the game ends once the ship has exploded. */
void player_invaded(Game *game);

int bullets_active(const Bullet *list, int count);

/* Fires an alien bullet, if the pool has room. */
void bullets_spawn_alien(Game *game, BulletKind kind, float x, float y,
                         float vx, float vy);

void bullets_update_player(Game *game, float dt);
void bullets_update_alien(Game *game, float dt);

void powerups_drop(Game *game, float x, float y, PowerKind kind);

/* A power-up to drop, with extra lives rarer than the rest. */
PowerKind powerups_random(Game *game);

void powerups_update(Game *game, float dt);

/* ---- game_aliens.c ---- */

/* Fills the formation from the wave's layout, warping in. */
void aliens_spawn_wave(Game *game);

/* A player's shot reached the alien at row, col. */
void aliens_shoot(Game *game, Bullet *bullet, int row, int col);

void aliens_animate(Game *game, float dt);
void aliens_march(Game *game, float dt);
void aliens_fire(Game *game, float dt);
void aliens_maybe_dive(Game *game, float dt);
void aliens_update_divers(Game *game, float dt);

/* ---- game_boss.c ---- */

void ufo_update(Game *game, float dt);

/* Whether the mothership can be shot now. */
bool ufo_hittable(const Game *game);

/* A player's shot brought the mothership down. */
void ufo_shot(Game *game);

/* The boss of this wave arrives at the top of the screen. */
void boss_start(Game *game);

void boss_update(Game *game, float dt);

/* Whether the boss can be shot now: arrived and not yet dying. */
bool boss_hittable(const Game *game);

/* A player's shot hit the boss. */
void boss_hurt(Game *game);

#endif
