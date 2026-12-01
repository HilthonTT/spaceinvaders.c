#ifndef SPACEINVADERS_HIGHSCORES_H
#define SPACEINVADERS_HIGHSCORES_H

#include "waves.h"

#include <stdbool.h>
#include <stddef.h>

enum {
  HIGHSCORES_MAX = 10,
  /* Arcade style: three letters. */
  HIGHSCORE_NAME_LEN = 3,
};

typedef struct {
  char name[HIGHSCORE_NAME_LEN + 1];
  int score;
  /* The wave the run ended on. */
  int wave;
  Difficulty difficulty;
} HighScore;

/* Best first. */
typedef struct {
  HighScore entries[HIGHSCORES_MAX];
  int count;
} HighScores;

/* The table a new player sees, so it is never empty. */
HighScores highscores_default(void);

/* Where score would rank, from 0, or -1 if it does not make the table. A
   score equal to one already there ranks below it. */
int highscores_rank(const HighScores *table, int score);

/* Inserts the entry at its rank, dropping the lowest if the table is full.
   Returns the rank, or -1 if it did not make the table. */
int highscores_insert(HighScores *table, const char *name, int score, int wave,
                      Difficulty difficulty);

/* Reads lines of "NAME SCORE WAVE DIFFICULTY", the difficulty being easy,
   normal or hard; without it, normal. Returns false and leaves the table
   empty if the text has no valid lines. */
bool highscores_parse(HighScores *table, const char *text);

bool highscores_format(const HighScores *table, char *out, size_t size);

#endif
