#include "settings.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

Settings settings_default(void) {
  return (Settings){
      .sfx_volume = 7,
      .music_volume = 6,
      .screen_shake = true,
      .scanlines = true,
      .fullscreen = false,
  };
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

static void apply(Settings *s, const char *key, const char *value) {
  if (strcmp(key, "sfx_volume") == 0) {
    parse_int(value, 0, SETTINGS_VOLUME_MAX, &s->sfx_volume);
  } else if (strcmp(key, "music_volume") == 0) {
    parse_int(value, 0, SETTINGS_VOLUME_MAX, &s->music_volume);
  } else if (strcmp(key, "screen_shake") == 0) {
    parse_bool(value, &s->screen_shake);
  } else if (strcmp(key, "scanlines") == 0) {
    parse_bool(value, &s->scanlines);
  } else if (strcmp(key, "fullscreen") == 0) {
    parse_bool(value, &s->fullscreen);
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

bool settings_format(const Settings *s, char *out, size_t size) {
  int n = snprintf(
      out, size,
      "sfx_volume = %d\n"
      "music_volume = %d\n"
      "screen_shake = %s\n"
      "scanlines = %s\n"
      "fullscreen = %s\n",
      s->sfx_volume, s->music_volume, s->screen_shake ? "true" : "false",
      s->scanlines ? "true" : "false", s->fullscreen ? "true" : "false");
  return n >= 0 && (size_t)n < size;
}
