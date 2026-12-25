#ifndef SPACEINVADERS_INPUT_H
#define SPACEINVADERS_INPUT_H

#include "game.h"
#include "settings.h"

#include <raylib.h>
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

/* The on-screen controls for playing on a touch screen. */
typedef enum {
  TOUCH_LEFT,
  TOUCH_RIGHT,
  TOUCH_FIRE,
  TOUCH_PAUSE,
  TOUCH_COUNT,
} TouchControl;

/* The key bindings to play with. The pointer is kept, so later changes to
   the settings apply at once. */
void input_use_settings(const Settings *settings);

/* Call once per frame, dt seconds after the last, before reading input. */
void input_update(float dt);

/* Whether action was pressed this frame, on the keyboard or any gamepad.
   Directions repeat while held, for menus. */
bool input_pressed(Action action);

/* Whether Enter was pressed this frame, other than as Alt+Enter, which
   toggles fullscreen. */
bool input_enter_pressed(void);

/* Whether button was pressed this frame on the gamepad in use. */
bool input_pad_pressed(int button);

/* The left mouse button, or a finger, pressed this frame, held, or
   released this frame. Use these rather than raylib's, which miss a tap
   too quick to last a frame. */
bool input_click_pressed(void);
bool input_click_down(void);
bool input_click_released(void);

/* The held controls for the game. */
GameInput input_game(void);

/* What was used last, so prompts and the mouse pointer can follow it. A
   tap counts as the mouse, so menus take taps as clicks. */
Device input_device(void);

/* Whether the touch controls work this frame: only while a wave is being
   played, so taps on menus do not also fire or pause. Call before
   input_update. */
void input_enable_touch(bool enabled);

/* Whether the screen is being played by touch: from the first touch until
   a key, a gamepad or the mouse is used. The touch controls then show,
   and the mouse pointer and key prompts do not. */
bool input_touch_shown(void);

/* Starts as if the screen had been touched, on a device played by touch,
   so the layout does not shift under the first tap. */
void input_assume_touch(void);

/* How many window pixels make one pixel on the browser page, for sizing
   the touch controls. 1 unless the canvas is drawn at a finer resolution
   than the page. */
void input_set_touch_scale(float scale);

/* Where control is drawn in a window w by h pixels: its centre and
   radius. */
void input_touch_place(TouchControl control, int w, int h, Vector2 *centre,
                       float *radius);

/* The height of the band along the bottom of a w by h window that the
   move and fire controls take. */
float input_touch_band(int w, int h);

/* Whether a finger is on control. */
bool input_touch_held(TouchControl control);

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
