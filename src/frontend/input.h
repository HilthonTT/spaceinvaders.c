#ifndef SPACEINVADERS_INPUT_H
#define SPACEINVADERS_INPUT_H

#include "game.h"
#include "settings.h"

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

/* The key bindings to play with. The pointer is kept, so later changes to
   the settings apply at once. */
void input_use_settings(const Settings *settings);

/* Call once per frame, dt seconds after the last, before reading input. */
void input_update(float dt);

/* Whether action was pressed this frame, on the keyboard or any gamepad.
   Directions repeat while held, for menus. */
bool input_pressed(Action action);

/* Whether button was pressed this frame on the gamepad in use. */
bool input_pad_pressed(int button);

/* The held controls for the game. */
GameInput input_game(void);

/* What was used last, so prompts and the mouse pointer can follow it. */
Device input_device(void);

/* A letter or digit typed this frame, upper case, or 0. */
char input_typed(void);

/* The raylib key first pressed this frame, or 0, for rebinding. */
int input_key_pressed(void);

/* A short name for a raylib key, such as "Space" or "Z". */
const char *input_key_name(int key);

/* Keys the menus need, which cannot be bound: Escape, Enter, F11,
   Backspace and Delete. */
bool input_key_reserved(int key);

/* The binding's name on screen, such as "Fire". */
const char *input_binding_label(Binding binding);

/* The binding's first key, or 0 if it has none. */
int input_binding_first(Binding binding);

/* The binding's keys by name, such as "Space Z J Up", into out. */
void input_binding_keys(Binding binding, char *out, size_t size);

#endif
