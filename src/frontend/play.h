#ifndef SPACEINVADERS_PLAY_H
#define SPACEINVADERS_PLAY_H

#include "app.h"

/* Starts a new game at wave (1 normally). */
void play_start(App *app, int wave);

/* Starts today's daily run: the same seed for everyone, at normal
   difficulty. */
void play_start_daily(App *app);

void play_update(App *app);

/* Adds the current game to the lasting stats, once, if it was played at
   all. Called when a game ends or is left early. */
void play_record(App *app);

/* For closing the program mid-game: records the game, and keeps a high
   score whose initials were being entered. */
void play_leave(App *app);

/* The world, on the canvas. */
void play_draw(const App *app);

/* The HUD and overlays, on the UI layer. */
void play_draw_ui(App *app);

/* Plays the sounds for the game's last events. */
void play_sounds(App *app, const Game *game);

/* Controls for a game that plays itself, for the menu backdrop and
   recordings. */
GameInput play_autopilot(const Game *game);

#endif
