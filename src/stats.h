#ifndef SPACEINVADERS_STATS_H
#define SPACEINVADERS_STATS_H

/* Totals across every game played, kept between runs in a small text
   file. */

#include "game.h"

#include <stdbool.h>
#include <stddef.h>

typedef struct {
  int games;
  /* The furthest wave reached in a game started at wave 1. */
  int best_wave;
  int total_score;
  int aliens;
  int motherships;
  int bosses;
  int shots;
  int hits;
  /* Seconds of play, not counting pauses. */
  int seconds;
} Stats;

/* Adds a finished or abandoned game. Totals stop at INT_MAX rather than
   wrapping. from_start says whether the game began at wave 1, since only
   those count towards the best wave. */
void stats_record(Stats *stats, const Game *game, bool from_start);

/* Reads "key = value" lines. Unknown keys and bad values are ignored, and
   anything missing is 0. */
Stats stats_parse(const char *text);

/* Writes stats in the form stats_parse reads. Returns false if out is too
   small. */
bool stats_format(const Stats *stats, char *out, size_t size);

#endif
