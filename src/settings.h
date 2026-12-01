#ifndef SPACEINVADERS_SETTINGS_H
#define SPACEINVADERS_SETTINGS_H

#include <stdbool.h>
#include <stddef.h>

enum { SETTINGS_VOLUME_MAX = 10 };

typedef struct {
  /* Sound effects and music, 0 to SETTINGS_VOLUME_MAX. */
  int sfx_volume;
  int music_volume;
  bool screen_shake;
  /* Draws faint scanlines over the screen, like an arcade monitor. */
  bool scanlines;
  bool fullscreen;
} Settings;

Settings settings_default(void);

/* Reads "key = value" lines. Unknown keys and bad values are ignored, so
   a damaged file still gives usable settings. */
Settings settings_parse(const char *text);

/* Writes settings in the form settings_parse reads. Returns false if out
   is too small. */
bool settings_format(const Settings *settings, char *out, size_t size);

#endif
