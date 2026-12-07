#ifndef SPACEINVADERS_SETTINGS_H
#define SPACEINVADERS_SETTINGS_H

#include "waves.h"

#include <stdbool.h>
#include <stddef.h>

/* Player preferences, kept between runs in a small text file. Key codes are
   raylib's, stored as plain numbers so this module needs no raylib. */

/* What a key can do in play. The menus keep fixed keys. */
typedef enum {
  BIND_LEFT,
  BIND_RIGHT,
  BIND_FIRE,
  BIND_PAUSE,
  BIND_COUNT,
} Binding;

/* How big the touch buttons are drawn. */
typedef enum {
  TOUCH_SIZE_SMALL,
  TOUCH_SIZE_MEDIUM,
  TOUCH_SIZE_LARGE,
  TOUCH_SIZE_COUNT,
} TouchSize;

enum {
  SETTINGS_VOLUME_MAX = 10,
  /* Keys per binding; 0 is an empty slot. */
  SETTINGS_KEYS = 4,
  SETTINGS_KEY_MAX = 511,
};

typedef int KeyBindings[BIND_COUNT][SETTINGS_KEYS];

typedef struct {
  /* 0 to SETTINGS_VOLUME_MAX. */
  int sfx_volume;
  /* The four-note beat the formation marches to, and the boss music. */
  int beat_volume;
  bool screen_shake;
  /* No white flashes over the screen or the boss, and steady warnings
     instead of blinking ones. */
  bool reduce_flashing;
  /* Blue and orange in place of green and red, for colour-blind
     players. */
  bool colour_blind;
  /* A bright ring around every enemy shot. */
  bool outline_shots;
  TouchSize touch_size;
  /* The fire button on the left and the move buttons on the right. */
  bool touch_left_handed;
  /* Draws faint scanlines over the screen, like an arcade monitor. */
  bool scanlines;
  bool fullscreen;
  /* For new games; one already going keeps its own. */
  Difficulty difficulty;
  KeyBindings keys;
} Settings;

Settings settings_default(void);

/* "Small", "Medium" or "Large". */
const char *settings_touch_size_name(TouchSize size);

/* The binding's name in the settings file, such as "fire". */
const char *settings_binding_id(Binding binding);

/* Binds key to slot of binding, first removing it from wherever else it is
   bound, so one key never does two things. key 0 clears the slot. */
void settings_bind(Settings *settings, Binding binding, int slot, int key);

/* The binding key is bound to, or -1. */
int settings_binding_for(const Settings *settings, int key);

/* Reads "key = value" lines. Unknown keys and bad values are ignored, so
   a damaged file still gives usable settings. */
Settings settings_parse(const char *text);

/* Writes settings in the form settings_parse reads. Returns false if out
   is too small. */
bool settings_format(const Settings *settings, char *out, size_t size);

#endif
