#include "stats.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The fields' names in the file, in file order. */
static const char *const FIELD_IDS[] = {
    "games",       "best_wave",  "total_score", "aliens",
    "motherships", "bosses",     "shots",       "hits",
    "seconds",     "best_combo", "daily_date",  "daily_best",
};

enum { FIELD_COUNT = (int)(sizeof(FIELD_IDS) / sizeof(FIELD_IDS[0])) };
_Static_assert(FIELD_COUNT == 12, "field() needs a case for every name");

/* The field named FIELD_IDS[i]. */
static int *field(Stats *s, int i) {
  switch (i) {
  case 0:
    return &s->games;
  case 1:
    return &s->best_wave;
  case 2:
    return &s->total_score;
  case 3:
    return &s->aliens;
  case 4:
    return &s->motherships;
  case 5:
    return &s->bosses;
  case 6:
    return &s->shots;
  case 7:
    return &s->hits;
  case 8:
    return &s->seconds;
  case 9:
    return &s->best_combo;
  case 10:
    return &s->daily_date;
  default:
    return &s->daily_best;
  }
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
  if (g->best_combo > s->best_combo) {
    s->best_combo = g->best_combo;
  }
}

bool stats_record_daily(Stats *s, int date, int score) {
  if (s->daily_date == date && score <= s->daily_best) {
    return false;
  }
  s->daily_date = date;
  s->daily_best = score;
  return true;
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
        if (strcmp(key, FIELD_IDS[i]) != 0) {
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

bool stats_format(const Stats *stats, char *out, size_t size) {
  Stats s = *stats;
  size_t used = 0;
  if (size == 0) {
    return false;
  }
  out[0] = '\0';
  for (int i = 0; i < FIELD_COUNT; i++) {
    int n = snprintf(out + used, size - used, "%s = %d\n", FIELD_IDS[i],
                     *field(&s, i));
    if (n < 0 || (size_t)n >= size - used) {
      return false;
    }
    used += (size_t)n;
  }
  return true;
}
