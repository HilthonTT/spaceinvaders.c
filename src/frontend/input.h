#ifndef SPACEINVADERS_INPUT_H
#define SPACEINVADERS_INPUT_H

#include "game.h"

#include <stdbool.h>

typedef enum {
  ACTION_UP,
  ACTION_DOWN,
  ACTION_LEFT,
  ACTION_RIGHT,
  ACTION_CONFIRM,
  ACTION_BACK,
  ACTION_PAUSE,
  ACTION_COUNT,
} Action;

typedef enum {
  DEVICE_KEYBOARD,
  DEVICE_MOUSE,
  DEVICE_GAMEPAD,
} Device;

/* Call once per frame, dt seconds after the last, before reading input. */
void input_update(float dt);

/* Whether action was pressed this frame, on the keyboard or any gamepad.
   Directions repeat while held, for menus. */
bool input_pressed(Action action);

/* The held controls for the game. */
GameInput input_game(void);

/* What was used last, so prompts and the mouse pointer can follow it. */
Device input_device(void);

/* A letter or digit typed this frame, upper case, or 0. */
char input_typed(void);

#endif
