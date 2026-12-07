#include "settings.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* raylib key codes, which settings.h stores as plain numbers. */
enum {
  KEY_CODE_SPACE = 32,
  KEY_CODE_A = 65,
  KEY_CODE_D = 68,
  KEY_CODE_J = 74,
  KEY_CODE_P = 80,
  KEY_CODE_Z = 90,
  KEY_CODE_RIGHT = 262,
  KEY_CODE_LEFT = 263,
  KEY_CODE_UP = 265,
};

static const char *const DIFFICULTY_IDS[DIFFICULTY_COUNT] = {"easy", "normal",
                                                             "hard"};

static const char *const TOUCH_SIZE_IDS[TOUCH_SIZE_COUNT] = {"small", "medium",
                                                             "large"};

static const char *const BINDING_IDS[BIND_COUNT] = {"left", "right", "fire",
                                                    "pause"};

Settings settings_default(void) {
  return (Settings){
      .sfx_volume = 7,
      .beat_volume = 6,
      .screen_shake = true,
      .scanlines = true,
      .fullscreen = false,
      .touch_size = TOUCH_SIZE_MEDIUM,
      .difficulty = DIFFICULTY_NORMAL,
      /* Escape pauses too, but is kept for the menus and not listed. */
      .keys =
          {
              [BIND_LEFT] = {KEY_CODE_LEFT, KEY_CODE_A},
              [BIND_RIGHT] = {KEY_CODE_RIGHT, KEY_CODE_D},
              [BIND_FIRE] = {KEY_CODE_SPACE, KEY_CODE_Z, KEY_CODE_J,
                             KEY_CODE_UP},
              [BIND_PAUSE] = {KEY_CODE_P},
          },
  };
}

const char *settings_touch_size_name(TouchSize size) {
  static const char *const NAMES[TOUCH_SIZE_COUNT] = {"Small", "Medium",
                                                      "Large"};
  return size >= 0 && size < TOUCH_SIZE_COUNT ? NAMES[size] : "";
}

const char *settings_binding_id(Binding binding) {
  return binding >= 0 && binding < BIND_COUNT ? BINDING_IDS[binding] : "";
}

static bool valid_key(int key) {
  return key > 0 && key <= SETTINGS_KEY_MAX;
}

void settings_bind(Settings *s, Binding binding, int slot, int key) {
  if (binding < 0 || binding >= BIND_COUNT || slot < 0 ||
      slot >= SETTINGS_KEYS) {
    return;
  }
  if (valid_key(key)) {
    for (int b = 0; b < BIND_COUNT; b++) {
      for (int k = 0; k < SETTINGS_KEYS; k++) {
        if (s->keys[b][k] == key) {
          s->keys[b][k] = 0;
        }
      }
    }
  } else {
    key = 0;
  }
  s->keys[binding][slot] = key;
}

int settings_binding_for(const Settings *s, int key) {
  if (!valid_key(key)) {
    return -1;
  }
  for (int b = 0; b < BIND_COUNT; b++) {
    for (int k = 0; k < SETTINGS_KEYS; k++) {
      if (s->keys[b][k] == key) {
        return b;
      }
    }
  }
  return -1;
}

static bool parse_int(const char *value, int lo, int hi, int *out) {
  char *end;
  long n = strtol(value, &end, 10);
  if (end == value || *end != '\0' || n < lo || n > hi) {
    return false;
  }
  *out = (int)n;
  return true;
}

static bool parse_bool(const char *value, bool *out) {
  if (strcmp(value, "true") == 0 || strcmp(value, "1") == 0) {
    *out = true;
    return true;
  }
  if (strcmp(value, "false") == 0 || strcmp(value, "0") == 0) {
    *out = false;
    return true;
  }
  return false;
}

/* Copies the text between start and end without surrounding spaces. */
static void trimmed(char *out, size_t size, const char *start,
                    const char *end) {
  while (start < end && (*start == ' ' || *start == '\t')) {
    start++;
  }
  while (end > start &&
         (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r')) {
    end--;
  }
  size_t len = (size_t)(end - start);
  if (len >= size) {
    len = size - 1;
  }
  memcpy(out, start, len);
  out[len] = '\0';
}

/* Reads "keys_fire = 32 90" into a binding's slots. A value with anything
   but key codes leaves the binding as it was; an empty one clears it. */
static void parse_keys(Settings *s, Binding binding, const char *value) {
  int keys[SETTINGS_KEYS] = {0};
  int n = 0;
  const char *at = value;
  while (*at != '\0') {
    char *end;
    long key = strtol(at, &end, 10);
    if (end == at || n >= SETTINGS_KEYS || key < 0 || key > SETTINGS_KEY_MAX ||
        (*end != ' ' && *end != '\0')) {
      return;
    }
    keys[n++] = (int)key;
    at = end;
    while (*at == ' ') {
      at++;
    }
  }
  for (int k = 0; k < SETTINGS_KEYS; k++) {
    s->keys[binding][k] = 0;
  }
  for (int k = 0; k < n; k++) {
    settings_bind(s, binding, k, keys[k]);
  }
}

static void apply(Settings *s, const char *key, const char *value) {
  if (strncmp(key, "keys_", 5) == 0) {
    for (int b = 0; b < BIND_COUNT; b++) {
      if (strcmp(key + 5, BINDING_IDS[b]) == 0) {
        parse_keys(s, (Binding)b, value);
      }
    }
  } else if (strcmp(key, "sfx_volume") == 0) {
    parse_int(value, 0, SETTINGS_VOLUME_MAX, &s->sfx_volume);
  } else if (strcmp(key, "beat_volume") == 0 ||
             /* What older versions called it. */
             strcmp(key, "music_volume") == 0) {
    parse_int(value, 0, SETTINGS_VOLUME_MAX, &s->beat_volume);
  } else if (strcmp(key, "screen_shake") == 0) {
    parse_bool(value, &s->screen_shake);
  } else if (strcmp(key, "reduce_flashing") == 0) {
    parse_bool(value, &s->reduce_flashing);
  } else if (strcmp(key, "colour_blind") == 0) {
    parse_bool(value, &s->colour_blind);
  } else if (strcmp(key, "outline_shots") == 0) {
    parse_bool(value, &s->outline_shots);
  } else if (strcmp(key, "touch_left_handed") == 0) {
    parse_bool(value, &s->touch_left_handed);
  } else if (strcmp(key, "touch_size") == 0) {
    for (int t = 0; t < TOUCH_SIZE_COUNT; t++) {
      if (strcmp(value, TOUCH_SIZE_IDS[t]) == 0) {
        s->touch_size = (TouchSize)t;
      }
    }
  } else if (strcmp(key, "scanlines") == 0) {
    parse_bool(value, &s->scanlines);
  } else if (strcmp(key, "fullscreen") == 0) {
    parse_bool(value, &s->fullscreen);
  } else if (strcmp(key, "difficulty") == 0) {
    for (int d = 0; d < DIFFICULTY_COUNT; d++) {
      if (strcmp(value, DIFFICULTY_IDS[d]) == 0) {
        s->difficulty = (Difficulty)d;
      }
    }
  }
}

Settings settings_parse(const char *text) {
  Settings s = settings_default();
  const char *line = text;

  while (*line != '\0') {
    const char *end = line + strcspn(line, "\n");
    const char *eq = memchr(line, '=', (size_t)(end - line));
    if (eq != NULL && line[0] != '#') {
      char key[32];
      char value[32];
      trimmed(key, sizeof(key), line, eq);
      trimmed(value, sizeof(value), eq + 1, end);
      apply(&s, key, value);
    }
    line = *end == '\n' ? end + 1 : end;
  }

  return s;
}

static const char *yes_no(bool value) {
  return value ? "true" : "false";
}

bool settings_format(const Settings *s, char *out, size_t size) {
  int n = snprintf(out, size,
                   "sfx_volume = %d\n"
                   "beat_volume = %d\n"
                   "screen_shake = %s\n"
                   "reduce_flashing = %s\n"
                   "colour_blind = %s\n"
                   "outline_shots = %s\n"
                   "touch_size = %s\n"
                   "touch_left_handed = %s\n"
                   "scanlines = %s\n"
                   "fullscreen = %s\n"
                   "difficulty = %s\n"
                   "# keys_ACTION = %d raylib key codes, 0 for none\n",
                   s->sfx_volume, s->beat_volume, yes_no(s->screen_shake),
                   yes_no(s->reduce_flashing), yes_no(s->colour_blind),
                   yes_no(s->outline_shots), TOUCH_SIZE_IDS[s->touch_size],
                   yes_no(s->touch_left_handed), yes_no(s->scanlines),
                   yes_no(s->fullscreen), DIFFICULTY_IDS[s->difficulty],
                   SETTINGS_KEYS);
  if (n < 0 || (size_t)n >= size) {
    return false;
  }
  size_t used = (size_t)n;
  for (int b = 0; b < BIND_COUNT; b++) {
    n = snprintf(out + used, size - used, "keys_%s =", BINDING_IDS[b]);
    if (n < 0 || (size_t)n >= size - used) {
      return false;
    }
    used += (size_t)n;
    for (int k = 0; k < SETTINGS_KEYS; k++) {
      n = snprintf(out + used, size - used, " %d", s->keys[b][k]);
      if (n < 0 || (size_t)n >= size - used) {
        return false;
      }
      used += (size_t)n;
    }
    if (size - used < 2) {
      return false;
    }
    out[used++] = '\n';
    out[used] = '\0';
  }
  return true;
}
