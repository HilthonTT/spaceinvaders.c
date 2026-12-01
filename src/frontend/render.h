#ifndef SPACEINVADERS_RENDER_H
#define SPACEINVADERS_RENDER_H

#include "app.h"
#include "fx.h"
#include "game.h"

/* The night sky behind everything, on the canvas. */
void render_background(float time);

/* The playfield on the canvas: bunkers, aliens, ships, bullets and
   effects, and the reserve ships if show_lives. */
void render_world(const Assets *assets, const Game *game, const Fx *fx,
                  float time, bool show_lives);

/* Score, lives, power-ups, the boss's health and wave banners, on the UI
   layer. */
void render_hud(const App *app, const Game *game);

/* Source rectangles on the sprite sheets, for menus that show sprites. */
Rectangle render_alien_frame(AlienKind kind, int frame);
Rectangle render_power_frame(PowerKind kind);
Rectangle render_ship_frame(int frame);
Rectangle render_ufo_frame(int frame);
Rectangle render_boss_frame(void);

#endif
