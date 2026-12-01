#include "stats.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The fields in file order, by name. */
typedef struct {
  const char *id;
  size_t offset;
} Field;

static const Field FIELDS[] = {
    {"games", offsetof(Stats, games)},
    {"best_wave", offsetof(Stats, best_wave)},
    {"total_score", offsetof(Stats, total_score)},
    {"aliens", offsetof(Stats, aliens)},
    {"motherships", offsetof(Stats, motherships)},
    {"bosses", offsetof(Stats, bosses)},
    {"shots", offsetof(Stats, shots)},
    {"hits", offsetof(Stats, hits)},
    {"seconds", offsetof(Stats, seconds)},
};

enum { FIELD_COUNT = (int)(sizeof(FIELDS) / sizeof(FIELDS[0])) };

static int *field(Stats *s, int i) {
  return (int *)(void *)((char *)s + FIELDS[i].offset);
}

static const int *field_const(const Stats *s, int i) {
  return (const int *)(const void *)((const char *)s + FIELDS[i].offset);
}

/* a + b for counts that are never negative, stopping at INT_MAX. */
static int add(int a, int b) {
  if (b <= 0) {
    return a;
  }
  return a > INT_MAX - b ? INT_MAX : a + b;
}

void stats_record(Stats *s, const Game *g, bool from_start) {
  s->games = add(s->games, 1);
  if (from_start && g->wave > s->best_wave) {
    s->best_wave = g->wave;
  }
  s->total_score = add(s->total_score, g->score);
  s->aliens = add(s->aliens, g->kills);
  s->motherships = add(s->motherships, g->ufos_downed);
  s->bosses = add(s->bosses, g->bosses_beaten);
  s->shots = add(s->shots, g->shots);
  s->hits = add(s->hits, g->hits);
  s->seconds = add(s->seconds, (int)g->time);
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

Stats stats_parse(const char *text) {
  Stats s = {0};
  const char *line = text;

  while (*line != '\0') {
    const char *end = line + strcspn(line, "\n");
    const char *eq = memchr(line, '=', (size_t)(end - line));
    if (eq != NULL && line[0] != '#') {
      char key[32];
      char value[32];
      trimmed(key, sizeof(key), line, eq);
      trimmed(value, sizeof(value), eq + 1, end);
      for (int i = 0; i < FIELD_COUNT; i++) {
        if (strcmp(key, FIELDS[i].id) != 0) {
          continue;
        }
        char *after;
        long n = strtol(value, &after, 10);
        if (after != value && *after == '\0' && n >= 0 && n <= INT_MAX) {
          *field(&s, i) = (int)n;
        }
      }
    }
    line = *end == '\n' ? end + 1 : end;
  }

  return s;
}

bool stats_format(const Stats *s, char *out, size_t size) {
  size_t used = 0;
  if (size == 0) {
    return false;
  }
  out[0] = '\0';
  for (int i = 0; i < FIELD_COUNT; i++) {
    int n = snprintf(out + used, size - used, "%s = %d\n", FIELDS[i].id,
                     *field_const(s, i));
    if (n < 0 || (size_t)n >= size - used) {
      return false;
    }
    used += (size_t)n;
  }
  return true;
}
