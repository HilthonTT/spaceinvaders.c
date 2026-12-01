#include "highscores.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

static void set_name(HighScore *entry, const char *name) {
  int n = 0;
  for (const char *c = name; *c != '\0' && n < HIGHSCORE_NAME_LEN; c++) {
    if (isalnum((unsigned char)*c)) {
      entry->name[n++] = (char)toupper((unsigned char)*c);
    }
  }
  while (n < HIGHSCORE_NAME_LEN) {
    entry->name[n++] = '-';
  }
  entry->name[n] = '\0';
}

HighScores highscores_default(void) {
  static const struct {
    const char *name;
    int score;
    int wave;
  } DEFAULTS[] = {
      {"ACE", 5000, 6}, {"ZAP", 4000, 5}, {"NOV", 3000, 4}, {"ION", 2500, 3},
      {"RAY", 2000, 3}, {"SOL", 1500, 2}, {"VEX", 1000, 2}, {"ORB", 750, 1},
      {"LUX", 500, 1},  {"KIT", 250, 1},
  };

  HighScores table = {0};
  for (size_t i = 0; i < sizeof(DEFAULTS) / sizeof(DEFAULTS[0]); i++) {
    highscores_insert(&table, DEFAULTS[i].name, DEFAULTS[i].score,
                      DEFAULTS[i].wave, DIFFICULTY_NORMAL);
  }
  return table;
}

int highscores_rank(const HighScores *table, int score) {
  if (score <= 0) {
    return -1;
  }
  for (int i = 0; i < table->count; i++) {
    if (score > table->entries[i].score) {
      return i;
    }
  }
  return table->count < HIGHSCORES_MAX ? table->count : -1;
}

int highscores_insert(HighScores *table, const char *name, int score, int wave,
                      Difficulty difficulty) {
  int rank = highscores_rank(table, score);
  if (rank < 0) {
    return -1;
  }

  int last = table->count < HIGHSCORES_MAX ? table->count : HIGHSCORES_MAX - 1;
  for (int i = last; i > rank; i--) {
    table->entries[i] = table->entries[i - 1];
  }

  HighScore *entry = &table->entries[rank];
  set_name(entry, name);
  entry->score = score;
  entry->wave = wave;
  entry->difficulty = difficulty >= 0 && difficulty < DIFFICULTY_COUNT
                          ? difficulty
                          : DIFFICULTY_NORMAL;
  if (table->count < HIGHSCORES_MAX) {
    table->count++;
  }
  return rank;
}

static const char *const DIFFICULTY_IDS[DIFFICULTY_COUNT] = {"easy", "normal",
                                                             "hard"};

static Difficulty parse_difficulty(const char *id) {
  for (int d = 0; d < DIFFICULTY_COUNT; d++) {
    if (strcmp(id, DIFFICULTY_IDS[d]) == 0) {
      return (Difficulty)d;
    }
  }
  return DIFFICULTY_NORMAL;
}

bool highscores_parse(HighScores *table, const char *text) {
  *table = (HighScores){0};
  const char *line = text;

  while (*line != '\0') {
    /* One line at a time: sscanf on the whole text would skip a blank line
       and read the next one twice, or take a short line's missing numbers
       from the line after it. */
    size_t len = strcspn(line, "\n");
    char buf[64];
    char name[16];
    char difficulty[16] = "normal";
    int score;
    int wave;
    if (len < sizeof(buf)) {
      memcpy(buf, line, len);
      buf[len] = '\0';
      if (sscanf(buf, " %15s %d %d %15s", name, &score, &wave, difficulty) >=
              3 &&
          score > 0 && wave > 0 && name[0] != '#') {
        highscores_insert(table, name, score, wave,
                          parse_difficulty(difficulty));
      }
    }
    line += len;
    if (*line == '\n') {
      line++;
    }
  }

  return table->count > 0;
}

bool highscores_format(const HighScores *table, char *out, size_t size) {
  size_t used = 0;
  out[0] = '\0';
  for (int i = 0; i < table->count; i++) {
    const HighScore *e = &table->entries[i];
    int n = snprintf(out + used, size - used, "%s %d %d %s\n", e->name,
                     e->score, e->wave, DIFFICULTY_IDS[e->difficulty]);
    if (n < 0 || (size_t)n >= size - used) {
      return false;
    }
    used += (size_t)n;
  }
  return true;
}
